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

#include "versions_manifest.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

namespace fs = std::filesystem;
using namespace tuxblox;

namespace {

fs::path scratch(const char *name) {
    const fs::path root = fs::temp_directory_path() / name;
    fs::remove_all(root);
    fs::create_directories(root);
    return root;
}

void installVersion(const fs::path &root, const std::string &hash, LaunchTarget target) {
    const fs::path dir = fs::path(prefixVersionsDir(root.string())) / hash;
    fs::create_directories(dir);
    std::ofstream(dir / targetExeName(target)) << "stub";
}

void recordInRegistry(const fs::path &root, const std::string &hash, const char *env) {
    fs::create_directories(root / "runtime" / "pfx");
    std::ofstream file(root / "runtime" / "pfx" / "user.reg", std::ios::app);
    file << "\n[Software\\\\ROBLOX Corporation\\\\Environments\\\\" << env << "] 1794745963\n"
         << "\"baseHost\"=\"www.roblox.com\"\n"
         << "\"version\"=\"" << hash << "\"\n";
}

const AppVersions &player(const VersionsManifest &m) { return m.player; }

bool lists(const AppVersions &av, const std::string &hash) {
    return std::any_of(av.installed.begin(), av.installed.end(),
                       [&](const InstalledVersion &v) { return v.hash == hash; });
}

void a_prefix_with_no_roblox_reports_nothing() {
    const fs::path root = scratch("tbx-ver-empty");
    const VersionsManifest m = loadInstalledVersions(root.string());
    assert(player(m).installed.empty());
    assert(player(m).activeHash.empty());
    assert(!player(m).bootstrapped);
    fs::remove_all(root);
}

void every_version_directory_is_listed() {
    const fs::path root = scratch("tbx-ver-list");
    installVersion(root, "version-one", LaunchTarget::Player);
    installVersion(root, "version-two", LaunchTarget::Player);
    const VersionsManifest m = loadInstalledVersions(root.string());
    assert(player(m).installed.size() == 2);
    assert(lists(player(m), "version-one") && lists(player(m), "version-two"));
    assert(player(m).bootstrapped);
    fs::remove_all(root);
}

void a_version_installed_behind_our_back_appears_on_the_next_read() {
    const fs::path root = scratch("tbx-ver-manual");
    installVersion(root, "version-one", LaunchTarget::Player);
    assert(loadInstalledVersions(root.string()).player.installed.size() == 1);

    installVersion(root, "version-two", LaunchTarget::Player);
    const VersionsManifest after = loadInstalledVersions(root.string());
    assert(after.player.installed.size() == 2);
    assert(lists(after.player, "version-two"));
    fs::remove_all(root);
}

void a_version_deleted_behind_our_back_disappears() {
    const fs::path root = scratch("tbx-ver-deleted");
    installVersion(root, "version-one", LaunchTarget::Player);
    installVersion(root, "version-two", LaunchTarget::Player);
    fs::remove_all(fs::path(prefixVersionsDir(root.string())) / "version-two");

    const VersionsManifest m = loadInstalledVersions(root.string());
    assert(m.player.installed.size() == 1);
    assert(!lists(m.player, "version-two"));
    fs::remove_all(root);
}

void the_version_roblox_records_is_the_active_one() {
    const fs::path root = scratch("tbx-ver-active");
    installVersion(root, "version-old", LaunchTarget::Player);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    installVersion(root, "version-new", LaunchTarget::Player);
    recordInRegistry(root, "version-old", "roblox-player");

    assert(loadInstalledVersions(root.string()).player.activeHash == "version-old");
    fs::remove_all(root);
}

void the_newest_directory_is_active_when_roblox_records_nothing() {
    const fs::path root = scratch("tbx-ver-newest");
    installVersion(root, "version-old", LaunchTarget::Player);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    installVersion(root, "version-new", LaunchTarget::Player);
    assert(loadInstalledVersions(root.string()).player.activeHash == "version-new");
    fs::remove_all(root);
}

void a_recorded_version_that_is_gone_falls_back_to_the_newest() {
    const fs::path root = scratch("tbx-ver-stale");
    installVersion(root, "version-here", LaunchTarget::Player);
    recordInRegistry(root, "version-deleted", "roblox-player");
    assert(loadInstalledVersions(root.string()).player.activeHash == "version-here");
    fs::remove_all(root);
}

void the_two_apps_do_not_see_each_others_versions() {
    const fs::path root = scratch("tbx-ver-split");
    installVersion(root, "version-player", LaunchTarget::Player);
    installVersion(root, "version-studio", LaunchTarget::Studio);

    const VersionsManifest m = loadInstalledVersions(root.string());
    assert(m.player.installed.size() == 1 && m.player.installed.front().hash == "version-player");
    assert(m.studio.installed.size() == 1 && m.studio.installed.front().hash == "version-studio");
    fs::remove_all(root);
}

void the_channel_comes_off_the_prefix() {
    const fs::path root = scratch("tbx-ver-channel");
    installVersion(root, "version-one", LaunchTarget::Player);
    fs::create_directories(root / "runtime" / "pfx");
    {
        std::ofstream file(root / "runtime" / "pfx" / "user.reg");
        file << "WINE REGISTRY Version 2\n\n"
             << "[Software\\\\ROBLOX Corporation\\\\Environments\\\\roblox-player] 1794745963\n"
             << "\"baseHost\"=\"www.roblox.com\"\n"
             << "\"version\"=\"version-one\"\n\n"
             << "[Software\\\\ROBLOX Corporation\\\\Environments\\\\RobloxPlayer\\\\Channel] 1794836230\n"
             << "\"www.roblox.com\"=\"zcanary\"\n";
    }
    assert(loadInstalledVersions(root.string()).player.installed.front().channel == "zcanary");
    fs::remove_all(root);
}

void an_unreadable_versions_directory_still_reports_what_roblox_recorded() {
    const fs::path root = scratch("tbx-ver-unreadable");
    installVersion(root, "version-one", LaunchTarget::Player);
    recordInRegistry(root, "version-one", "roblox-player");
    const fs::path dir = fs::path(prefixVersionsDir(root.string()));
    fs::permissions(dir, fs::perms::none);

    const VersionsManifest m = loadInstalledVersions(root.string());
    fs::permissions(dir, fs::perms::owner_all);

    // Offering to install over a Roblox that is sitting right there is the worse failure.
    assert(m.player.installed.size() == 1);
    assert(m.player.activeHash == "version-one");
    assert(m.player.bootstrapped);
    fs::remove_all(root);
}

void appVersionsFor_picks_the_right_half() {
    VersionsManifest m;
    m.player.activeHash = "p";
    m.studio.activeHash = "s";
    assert(appVersionsFor(m, LaunchTarget::Player).activeHash == "p");
    assert(appVersionsFor(m, LaunchTarget::Studio).activeHash == "s");
}

void newestAddedVersion_names_what_an_update_put_there() {
    const fs::path root = scratch("tbx-ver-added");
    installVersion(root, "version-before", LaunchTarget::Player);
    const std::vector<std::string> before = scanPrefixVersions(root.string(), LaunchTarget::Player);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    installVersion(root, "version-after", LaunchTarget::Player);
    const std::vector<std::string> after = scanPrefixVersions(root.string(), LaunchTarget::Player);

    assert(newestAddedVersion(root.string(), before, after) == "version-after");
    assert(newestAddedVersion(root.string(), after, after).empty());
    fs::remove_all(root);
}

} // namespace

int main() {
    a_prefix_with_no_roblox_reports_nothing();
    every_version_directory_is_listed();
    a_version_installed_behind_our_back_appears_on_the_next_read();
    a_version_deleted_behind_our_back_disappears();
    the_version_roblox_records_is_the_active_one();
    the_newest_directory_is_active_when_roblox_records_nothing();
    a_recorded_version_that_is_gone_falls_back_to_the_newest();
    the_two_apps_do_not_see_each_others_versions();
    the_channel_comes_off_the_prefix();
    an_unreadable_versions_directory_still_reports_what_roblox_recorded();
    appVersionsFor_picks_the_right_half();
    newestAddedVersion_names_what_an_update_put_there();
    std::printf("test_versions_manifest: all passed\n");
    return 0;
}
