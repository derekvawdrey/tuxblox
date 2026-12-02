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
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

static void touch(const fs::path& p) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << "x";
}

int main() {
    using namespace tuxblox::macclient;

    const fs::path tmp = fs::temp_directory_path() / "tuxblox_mac_client_test";
    fs::remove_all(tmp);

    const fs::path app = tmp / "RobloxPlayer.app";
    const fs::path macos = app / "Contents" / "MacOS";
    touch(app / "Contents" / "Info.plist");
    touch(macos / "RobloxPlayer");
    touch(macos / "libmimalloc.3.dylib");
    touch(macos / "RobloxMenuBar.app" / "Contents" / "MacOS" / "RobloxMenuBar");
    touch(macos / "RobloxPlayerInstaller.app" / "Contents" / "MacOS" / "RobloxPlayerInstaller");

    assert(stripUpdater(app.string()));
    assert(!fs::exists(macos / "RobloxPlayerInstaller.app"));
    assert(fs::is_regular_file(macos / "RobloxPlayer"));
    assert(fs::is_regular_file(macos / "libmimalloc.3.dylib"));
    assert(fs::is_regular_file(macos / "RobloxMenuBar.app" / "Contents" / "MacOS" / "RobloxMenuBar"));
    assert(fs::is_regular_file(app / "Contents" / "Info.plist"));

    // nothing left to strip.
    assert(!stripUpdater(app.string()));

    // A bundle that was never unpacked is not an error.
    assert(!stripUpdater((tmp / "missing.app").string()));

    {
        const fs::path install = tmp / "install";
        const fs::path built = install / "runtime" / "player" / "version-abc123def456" /
                               "RobloxPlayer.app" / "Contents";
        touch(built / "MacOS" / "RobloxPlayer");
        std::ofstream(built / "Info.plist")
            << "<plist><dict>\n\t<key>CFBundleShortVersionString</key>\n"
            << "\t<string>0.749.0.7491426</string>\n</dict></plist>\n";

        Build found;
        assert(installedBuild(install.string(), found));
        assert(found.upload == "version-abc123def456");
        assert(found.version == "0.749.0.7491426");
        assert(hasInstalledClient(install.string()));

        touch(install / "runtime" / "player" / "notaversion" / "RobloxPlayer.app" / "Contents" /
              "MacOS" / "RobloxPlayer");
        assert(installedBuild(install.string(), found));
        assert(found.upload == "version-abc123def456");

        fs::remove(built / "MacOS" / "RobloxPlayer");
        assert(!installedBuild(install.string(), found));
        assert(!hasInstalledClient(install.string()));
    }

    // no client directory at all is not an error either.
    assert(!hasInstalledClient((tmp / "empty").string()));

    // removeBuild takes the build away, and refuses anything that is not a build identifier: the
    // caller hands it a hash that becomes a path.
    {
        const fs::path install = tmp / "removable";
        const fs::path root = install / "runtime" / "player";
        const fs::path built = root / "version-0123456789abcdef" / "RobloxPlayer.app" / "Contents";
        touch(built / "MacOS" / "RobloxPlayer");
        std::ofstream(built / "Info.plist")
            << "<plist><dict>\n\t<key>CFBundleShortVersionString</key>\n"
            << "\t<string>0.748.0.7481526</string>\n</dict></plist>\n";
        touch(root / "version-0123456789abcdef.integrity");

        assert(!removeBuild(install.string(), ".."));
        assert(!removeBuild(install.string(), "/etc"));
        assert(!removeBuild(install.string(), "version-not-hex"));
        assert(hasInstalledClient(install.string()));

        assert(removeBuild(install.string(), "version-0123456789abcdef"));
        assert(!hasInstalledClient(install.string()));
        assert(!fs::exists(root / "version-0123456789abcdef"));
        assert(!fs::exists(root / "version-0123456789abcdef.integrity"));

        // Removing what is already gone is not a failure.
        assert(removeBuild(install.string(), "version-0123456789abcdef"));
    }

    fs::remove_all(tmp);
    std::printf("mac_client ok\n");
    return 0;
}
