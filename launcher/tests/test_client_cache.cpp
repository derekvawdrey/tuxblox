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

#include "client_cache.h"

#include "prefix_user.h"

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;
using namespace tuxblox;

namespace {

struct TempDir {
    fs::path dir;
    explicit TempDir(const std::string& name)
        : dir(fs::temp_directory_path() / ("tuxblox-cache-" + name)) {
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir, ec);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
    std::string path() const { return dir.string(); }
};

void writeFile(const fs::path& path, const std::string& body) {
    fs::create_directories(path.parent_path());
    std::ofstream(path) << body;
}

void it_adds_up_the_shards() {
    TempDir dir("size");
    const fs::path cache = fs::path(dir.path()) / "rbx-storage";
    writeFile(cache / "00" / "a", std::string(1000, 'x'));
    writeFile(cache / "ff" / "b", std::string(2000, 'x'));
    assert(measureClientCache(cache.string()) == 3000);
}

void a_missing_cache_measures_zero() {
    assert(measureClientCache("/does/not/exist/rbx-storage") == 0);
}

void the_path_follows_the_drive_rather_than_the_install_root() {
    // The layer relocates Roblox's data, so the cache is wherever the drive points.
    const std::string expected = robloxDataDir("/opt/tuxblox") + "/rbx-storage";
    assert(clientCachePath("/opt/tuxblox") == expected);
}

void clearing_leaves_the_folder_behind() {
    TempDir dir("clear");
    const fs::path cache = fs::path(dir.path()) / "rbx-storage";
    writeFile(cache / "00" / "a", "x");
    assert(clearClientCache(cache.string()));
    assert(fs::exists(cache));
    assert(fs::is_empty(cache));
}

void clearing_a_path_that_is_not_a_cache_is_refused() {
    TempDir dir("refuse");
    writeFile(fs::path(dir.path()) / "keep", "x");
    assert(!clearClientCache(dir.path()));
    assert(fs::exists(fs::path(dir.path()) / "keep"));
}

void clearing_something_that_is_not_there_is_refused() {
    assert(!clearClientCache("/does/not/exist/rbx-storage"));
}

} // namespace

int main() {
    it_adds_up_the_shards();
    a_missing_cache_measures_zero();
    the_path_follows_the_drive_rather_than_the_install_root();
    clearing_leaves_the_folder_behind();
    clearing_a_path_that_is_not_a_cache_is_refused();
    clearing_something_that_is_not_there_is_refused();
    std::printf("client_cache: all tests passed\n");
    return 0;
}
