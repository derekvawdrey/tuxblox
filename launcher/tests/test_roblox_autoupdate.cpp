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

#include "roblox_autoupdate.h"
#include "versions_manifest.h"
#include <cassert>
#include <vector>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <optional>
#include <string>

namespace fs = std::filesystem;

int main() {
    using namespace tuxblox;

    // With a drive on disk, the paths follow the account folder that is in it.
    {
        const fs::path base = fs::temp_directory_path() / "tuxblox_test_autoupdate_account";
        fs::remove_all(base);
        fs::create_directories(base / "runtime/pfx/drive_c/users/cherry");
        assert(robloxVersionsDir(base.string()) ==
               (base / "runtime/pfx/drive_c/users/cherry/AppData/Local/Roblox/Versions").string());
        fs::remove_all(base);
    }

    assert(robloxVersionsDir("/home/a/.tuxblox") ==
           "/home/a/.tuxblox/runtime/pfx/drive_c/users/user/AppData/Local/Roblox/Versions");

    // The setting is now the only thing that decides: the program it runs is this one.
    {
        Settings on;
        on.autoUpdateRoblox = true;
        Settings off;
        off.autoUpdateRoblox = false;
        assert(shouldRunUpdateCheck(on));
        assert(!shouldRunUpdateCheck(off));

        // Resolution is /proc/self/exe and nothing else; a readable one is this test binary.
        assert(ownExePath().has_value());
        assert(!ownExePath()->empty());
        assert(ownExePath()->front() == '/');

        // An unresolvable executable skips the check rather than blocking the launch.
        const std::optional<std::string> none;
        const std::optional<std::string> some{"/usr/bin/true"};
        assert(canRunUpdateCheck(on, some));
        assert(!canRunUpdateCheck(on, none));
        assert(!canRunUpdateCheck(off, some));
        assert(!canRunUpdateCheck(off, none));
    }

    // The environment handed to the child names the app being launched, so
    // --update-roblox resolves the right binaryType.
    {
        const auto player = updateEnvironment("/home/a/.tuxblox", LaunchTarget::Player);
        bool sawApp = false, sawDir = false;
        for (const auto& pair : player) {
            if (pair == "TUXBLOX_BOOTSTRAPPER_DOWNLOAD_APP=player") sawApp = true;
            if (pair == "TUXBLOX_BOOTSTRAPPER_INSTALL_DIR=/home/a/.tuxblox/runtime/pfx/drive_c/"
                        "users/user/AppData/Local/Roblox/Versions") sawDir = true;
        }
        assert(sawApp && sawDir);

        const auto studio = updateEnvironment("/home/a/.tuxblox", LaunchTarget::Studio);
        bool sawStudio = false;
        for (const auto& pair : studio) {
            if (pair == "TUXBLOX_BOOTSTRAPPER_DOWNLOAD_APP=studio") sawStudio = true;
        }
        assert(sawStudio);
    }

    // removeSupersededVersions() deletes the other builds of ONE app, and nothing else.
    {
        const fs::path base = fs::temp_directory_path() / "tuxblox_test_autoupdate_prune";
        fs::remove_all(base);
        const fs::path versions = fs::path(robloxVersionsDir(base.string()));
        fs::create_directories(versions);

        auto makeVersion = [&](const char* hash, const char* exe) {
            fs::create_directories(versions / hash);
            FILE* f = fopen((versions / hash / exe).string().c_str(), "w");
            assert(f);
            fclose(f);
        };
        auto makeArchive = [&](const char* hash) {
            FILE* f = fopen((versions / (std::string(hash) + ".zip")).string().c_str(), "w");
            assert(f);
            fclose(f);
        };

        makeVersion("version-keep", "RobloxPlayerBeta.exe");
        makeVersion("version-old", "RobloxPlayerBeta.exe");
        makeVersion("version-studio", "RobloxStudioBeta.exe");
        makeArchive("version-old");
        makeArchive("version-studio");

        removeSupersededVersions(base.string(), LaunchTarget::Player, "version-keep");

        assert(fs::exists(versions / "version-keep"));          // the one just installed stays
        assert(!fs::exists(versions / "version-old"));          // the superseded Player build goes
        assert(!fs::exists(versions / "version-old.zip"));      // and so does its leftover archive
        assert(fs::exists(versions / "version-studio"));        // the other app is never touched
        assert(fs::exists(versions / "version-studio.zip"));

        // An update that installed nothing must not delete anything: the active version is then
        // one the user chose on purpose.
        makeVersion("version-second", "RobloxPlayerBeta.exe");
        removeSupersededVersions(base.string(), LaunchTarget::Player, "");
        assert(fs::exists(versions / "version-keep"));
        assert(fs::exists(versions / "version-second"));

        fs::remove_all(base);
    }


    // The collection rule is now "what the update just installed, what Roblox points at, and what is
    // still running". Nothing else survives, and no record of anybody's earlier choice exists to consult.
    {
        const fs::path base = fs::temp_directory_path() / "tuxblox_test_autoupdate_collect";
        fs::remove_all(base);
        const fs::path versions = fs::path(robloxVersionsDir(base.string()));
        fs::create_directories(versions);
        auto makeVersion = [&](const char* hash) {
            fs::create_directories(versions / hash);
            FILE* f = fopen((versions / hash / "RobloxPlayerBeta.exe").string().c_str(), "w");
            assert(f);
            fclose(f);
        };

        makeVersion("version-latest");
        makeVersion("version-stale");

        removeSupersededVersions(base.string(), LaunchTarget::Player, "version-latest");

        assert(fs::exists(versions / "version-latest"));
        assert(!fs::exists(versions / "version-stale"));
        fs::remove_all(base);
    }

    // What Roblox has recorded as its own is kept even when the updater just installed another.
    {
        const fs::path base = fs::temp_directory_path() / "tuxblox_test_autoupdate_keepactive";
        fs::remove_all(base);
        const fs::path versions = fs::path(robloxVersionsDir(base.string()));
        fs::create_directories(versions);
        for (const char* hash : {"version-latest", "version-active"}) {
            fs::create_directories(versions / hash);
            FILE* f = fopen((versions / hash / "RobloxPlayerBeta.exe").string().c_str(), "w");
            assert(f);
            fclose(f);
        }
        fs::create_directories(base / "runtime" / "pfx");
        {
            std::ofstream reg(base / "runtime" / "pfx" / "user.reg");
            reg << "WINE REGISTRY Version 2\n\n"
                << "[Software\\\\ROBLOX Corporation\\\\Environments\\\\roblox-player] 1794745963\n"
                << "\"version\"=\"version-active\"\n";
        }

        removeSupersededVersions(base.string(), LaunchTarget::Player, "version-latest");
        assert(fs::exists(versions / "version-active"));
        fs::remove_all(base);
    }

    // Nothing installed means nothing is superseded, so the whole collection is skipped.
    {
        const fs::path base = fs::temp_directory_path() / "tuxblox_test_autoupdate_noop";
        fs::remove_all(base);
        const fs::path versions = fs::path(robloxVersionsDir(base.string()));
        fs::create_directories(versions / "version-only");
        FILE* f = fopen((versions / "version-only" / "RobloxPlayerBeta.exe").string().c_str(), "w");
        assert(f);
        fclose(f);

        removeSupersededVersions(base.string(), LaunchTarget::Player, "");
        assert(fs::exists(versions / "version-only"));
        fs::remove_all(base);
    }


    // The collector only ever touches the drive, so a macOS-client app has nothing here to collect
    // and a build it left in the drive from the Windows days is not the updater's to remove.
    {
        const fs::path base = fs::temp_directory_path() / "tuxblox_test_autoupdate_macplayer";
        fs::remove_all(base);
        const fs::path versions = fs::path(robloxVersionsDir(base.string()));
        fs::create_directories(versions / "version-leftover");
        FILE* f = fopen((versions / "version-leftover" / "RobloxPlayerBeta.exe").string().c_str(), "w");
        assert(f);
        fclose(f);

        Settings settings;
        settings.autoUpdateRoblox = true;
        runRobloxUpdateCheck(base.string(), LaunchTarget::Player, settings);
        assert(fs::exists(versions / "version-leftover"));
        fs::remove_all(base);
    }

    printf("roblox_autoupdate: all tests passed\n");
    return 0;
}
