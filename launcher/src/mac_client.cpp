// TuxBlox - Linux Compatibility Layer for the Roblox Engine
// Copyright (C) 2026 TuxBlox Developers
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <https://www.gnu.org/licenses/>.

#include "mac_client.h"

#include "checksum.h"
#include "install_paths.h"
#include "downloader.h"
#include "mac_signature.h"
#include "roblox_deploy.h"
#include "tar_extract.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;
namespace tuxblox::macclient {

namespace {

struct Kind {
    const char* dir;
    const char* identifier;
    const char* app;
    const char* exe;
    const char* zip;
    const char* binaryType;
};

constexpr Kind kPlayer{"player", "com.roblox.RobloxPlayer", "RobloxPlayer.app",
                       "RobloxPlayer", "RobloxPlayer.zip", "MacPlayer"};
constexpr Kind kStudio{"studio", "com.Roblox.RobloxStudio", "RobloxStudio.app",
                       "RobloxStudio", "RobloxStudioApp.zip", "MacStudio"};

const Kind& kindFor(LaunchTarget target) {
    return target == LaunchTarget::Studio ? kStudio : kPlayer;
}

const std::array<const char*, 3> kSetupHosts = {{
    "https://setup.rbxcdn.com",
    "https://setup-aws.rbxcdn.com",
    "https://setup-ak.rbxcdn.com",
}};

std::string bundleVersion(const fs::path& app) {
    std::ifstream in(app / "Contents" / "Info.plist");
    std::string line;
    while (std::getline(in, line)) {
        if (line.find("CFBundleShortVersionString") == std::string::npos) continue;
        if (!std::getline(in, line)) break;
        const size_t open = line.find("<string>");
        const size_t close = line.rfind("</string>");
        if (open == std::string::npos || close == std::string::npos || close <= open + 8) break;
        return line.substr(open + 8, close - open - 8);
    }
    return std::string();
}

void writeAtomically(const fs::path& path, const std::string& contents) {
    const fs::path temp = path.string() + ".new";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) throw std::runtime_error("cannot write " + temp.string());
        out << contents;
        out.flush();
        if (!out) throw std::runtime_error("cannot write " + temp.string());
    }
    fs::rename(temp, path);
}

std::string manifestFor(const fs::path& app) {
    std::vector<std::string> lines;
    const fs::path contents = app / "Contents";
    fs::recursive_directory_iterator it(contents), end;
    for (; it != end; ++it) {
        if (!it->is_regular_file()) continue;
        const std::string rel = fs::relative(it->path(), contents).generic_string();
        if (rel.rfind("MacOS/ClientSettings/", 0) == 0) continue;
        lines.push_back(sha256File(it->path().string()) + "  " + rel);
    }
    std::sort(lines.begin(), lines.end());
    std::string out;
    for (const std::string& line : lines) out += line + "\n";
    return out;
}

Build buildAt(const fs::path& root, const std::string& upload, const std::string& version,
              const Kind& kind) {
    const fs::path dir = root / upload;
    const fs::path app = dir / kind.app;
    return Build{upload, version, dir.string(), app.string(),
                 (app / "Contents" / "MacOS" / kind.exe).string()};
}

} // namespace

bool stripUpdater(const std::string& app) {
    const std::string suffix = "Installer.app";
    std::error_code ec;
    std::vector<fs::path> found;
    fs::directory_iterator it(fs::path(app) / "Contents" / "MacOS", ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        const std::string name = it->path().filename().string();
        if (name.size() > suffix.size() &&
            name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
            found.push_back(it->path());
    }
    // removing during the walk invalidates the iterator.
    for (const fs::path& path : found) fs::remove_all(path, ec);
    return !found.empty();
}

bool servesTarget(LaunchTarget target) {
    return target == LaunchTarget::Player;
}

bool removeBuild(const std::string& installDir, const std::string& upload, LaunchTarget target) {
    if (!validUpload(upload)) return false;
    const fs::path root(clientRoot(installDir, target));
    std::error_code ec;
    fs::remove_all(root / upload, ec);
    if (ec) return false;
    fs::remove(root / (upload + ".integrity"), ec);
    return true;
}

std::string clientRoot(const std::string& installDir, LaunchTarget target) {
    return (fs::path(installDir) / "runtime" / kindFor(target).dir).string();
}

bool validUpload(const std::string& upload) {
    if (upload.rfind("version-", 0) != 0 || upload.size() <= 8) return false;
    return std::all_of(upload.begin() + 8, upload.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    });
}

std::string setupUrl(const std::string& host, const std::string& channel,
                     const std::string& upload, LaunchTarget target) {
    std::string base = host;
    while (!base.empty() && base.back() == '/') base.pop_back();
    if (!channel.empty() && channel != "live" && channel != "production")
        base += "/channel/" + channel + "/common";
    return base + "/mac/" + upload + "-" + kindFor(target).zip;
}

bool installedBuild(const std::string& installDir, Build& out, LaunchTarget target) {
    const fs::path root(clientRoot(installDir, target));
    const Kind& kind = kindFor(target);
    std::error_code ec;
    fs::directory_iterator dir(root, ec), end;
    if (ec) return false;

    bool found = false;
    for (; dir != end; dir.increment(ec)) {
        if (ec) return false;
        const std::string upload = dir->path().filename().string();
        if (!validUpload(upload)) continue;
        const Build build = buildAt(root, upload, bundleVersion(dir->path() / kind.app), kind);
        std::error_code exeEc;
        if (!fs::is_regular_file(build.exe, exeEc) || exeEc) continue;
        if (found && fs::last_write_time(build.dir, exeEc) <= fs::last_write_time(out.dir, exeEc))
            continue;
        out = build;
        found = true;
    }
    return found;
}

bool hasInstalledClient(const std::string& installDir, LaunchTarget target) {
    Build build;
    return installedBuild(installDir, build, target);
}

bool integrityIntact(const std::string& installDir, LaunchTarget target) {
    Build build;
    if (!installedBuild(installDir, build, target)) return false;
    const fs::path root(clientRoot(installDir, target));
    std::ifstream saved(root / (build.upload + ".integrity"));
    if (!saved) return false;
    std::set<std::string> expected;
    std::string line;
    while (std::getline(saved, line))
        if (!line.empty()) expected.insert(line);

    std::set<std::string> actual;
    std::istringstream now(manifestFor(build.app));
    while (std::getline(now, line))
        if (!line.empty()) actual.insert(line);

    return expected == actual;
}

namespace {

bool fetchVersion(const std::string& channel, std::string& upload, std::string& version,
                  std::string& error, const Kind& kind) {
    try {
        const std::string json = fetchClientVersionJson(kind.binaryType, normalizeChannel(channel));
        upload = parseClientVersionHash(json);
        version = parseClientVersionNumber(json);
    } catch (const std::exception& e) {
        error = std::string("cannot get the current version: ") + e.what();
        return false;
    }
    if (!validUpload(upload)) {
        error = "Roblox returned an invalid version identifier";
        return false;
    }
    return true;
}

bool downloadZip(const fs::path& root, const std::string& channel, const std::string& upload,
                 const std::function<void(uint64_t, uint64_t)>& onProgress, std::string& error,
                 LaunchTarget target, const std::atomic<bool>* cancel) {
    const fs::path zip = root / (upload + ".zip");
    for (const char* host : kSetupHosts) {
        const DownloadOutcome outcome = downloadFile(
            setupUrl(host, normalizeChannel(channel), upload, target), zip.string(), onProgress,
            cancel);
        std::error_code ec;
        if (outcome.result == DownloadResult::Ok && fs::is_regular_file(zip, ec) &&
            fs::file_size(zip, ec) > 0)
            return true;
        if (cancel && cancel->load()) break;
    }
    error = "cannot download the Roblox client";
    return false;
}

bool stageAndVerify(const fs::path& root, const std::string& upload, const std::string& version,
                    Build& staged, std::string& error, const Kind& kind) {
    std::error_code ec;
    const fs::path staging = root / (upload + ".partial");
    fs::remove_all(staging, ec);
    fs::create_directories(staging, ec);
    if (ec) {
        error = "cannot create the staging directory";
        return false;
    }
    try {
        extractZip((root / (upload + ".zip")).string(), staging.string());
    } catch (const std::exception& e) {
        fs::remove_all(staging, ec);
        error = std::string("cannot unpack the client: ") + e.what();
        return false;
    }

    const fs::path app = staging / kind.app;
    staged = Build{upload, version, staging.string(), app.string(),
                   (app / "Contents" / "MacOS" / kind.exe).string()};
    auto refuse = [&](const std::string& why) {
        fs::remove_all(staging, ec);
        error = why;
        return false;
    };
    if (!fs::is_regular_file(app / "Contents" / "Info.plist"))
        return refuse("the downloaded bundle has no Info.plist");
    const std::string reason = verifyAppSignature(staged.app, kind.identifier);
    if (!reason.empty()) return refuse("client signature refused: " + reason);
    stripUpdater(staged.app);
    return true;
}

bool installVerified(const fs::path& root, const Build& staged, std::string& error) {
    std::error_code ec;
    try {
        writeAtomically(root / (staged.upload + ".integrity"), manifestFor(staged.app));
        fs::remove_all(root / staged.upload, ec);
        fs::rename(staged.dir, root / staged.upload);
    } catch (const std::exception& e) {
        error = std::string("cannot install the verified client: ") + e.what();
        return false;
    }
    fs::remove_all(root / (staged.upload + ".zip"), ec);
    return true;
}

void removeStaleBuilds(const fs::path& root, const std::string& upload) {
    std::error_code ec;
    fs::directory_iterator dir(root), end;
    for (; dir != end; dir.increment(ec)) {
        if (ec) break;
        const std::string name = dir->path().filename().string();
        if (name == upload || name == upload + ".integrity") continue;
        if (name.rfind("version-", 0) == 0 || name.find(".zip") != std::string::npos ||
            name.find(".partial") != std::string::npos || name.find(".integrity") != std::string::npos)
            fs::remove_all(dir->path(), ec);
    }
}

} // namespace

EnsureResult ensureCurrent(const std::string& installDir, const std::string& channel,
                           const std::function<void(uint64_t, uint64_t)>& onProgress,
                           LaunchTarget target, bool force, const std::atomic<bool>* cancel) {
    EnsureResult result;
    const Kind& kind = kindFor(target);
    const fs::path root(clientRoot(installDir, target));
    std::string error;

    std::string upload, version;
    if (!fetchVersion(channel, upload, version, error, kind)) {
        result.error = error;
        return result;
    }

    Build current;
    if (!force && installedBuild(installDir, current, target) && current.upload == upload &&
        current.version == version && integrityIntact(installDir, target)) {
        // only after the manifest matched.
        if (stripUpdater(current.app)) {
            try {
                writeAtomically(root / (current.upload + ".integrity"), manifestFor(current.app));
            } catch (const std::exception&) {
                // A stale manifest just reinstalls next launch.
            }
        }
        result.ok = true;
        result.build = current;
        return result;
    }

    std::error_code ec;
    fs::create_directories(root, ec);
    if (ec) {
        result.error = "cannot create the client directory";
        return result;
    }

    if (!downloadZip(root, channel, upload, onProgress, error, target, cancel)) {
        result.error = error;
        return result;
    }
    Build staged;
    if (!stageAndVerify(root, upload, version, staged, error, kind)) {
        result.error = error;
        return result;
    }
    if (!installVerified(root, staged, error)) {
        result.error = error;
        return result;
    }
    removeStaleBuilds(root, upload);

    result.ok = true;
    result.build = buildAt(root, upload, version, kind);
    return result;
}

std::string writeAppSettings(const Build& build, const std::string& settingsJson) {
    std::error_code ec;
    const fs::path dir = fs::path(build.exe).parent_path() / "ClientSettings";
    fs::create_directories(dir, ec);
    if (ec) return "cannot create ClientSettings";
    try {
        writeAtomically(dir / "ClientAppSettings.json", settingsJson);
    } catch (const std::exception& e) {
        return e.what();
    }
    return std::string();
}

std::string resolveRosemary(const std::string& installDir) {
    return compatDirUnder(installDir) + "/rosemary";
}

std::vector<std::string> clientLaunchArgs(const std::string& executable,
                                          const std::string& deepLink) {
    std::vector<std::string> args{"run", executable};
    if (deepLink.empty()) return args;
    if (deepLink.front() == '/') {
        args.push_back(deepLink);
        return args;
    }
    args.push_back("-protocolString");
    args.push_back(deepLink);
    return args;
}

std::string guestPathFor(const std::string& hostPath) {
    std::error_code ec;
    const fs::path canonical = fs::canonical(hostPath, ec);
    if (ec) return std::string();
    return "/Volumes/Host" + canonical.generic_string();
}

} // namespace tuxblox::macclient
