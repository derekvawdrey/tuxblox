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

#include "license_tree.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace {

std::string scratch(const char* name) {
    const fs::path dir = fs::temp_directory_path() / (std::string("tuxblox-lic-launcher-") + name);
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir.string();
}

void a_missing_tree_is_created() {
    const std::string root = scratch("missing");
    assert(tuxblox::ensureLicenseTree(root));
    assert(fs::exists(fs::path(root) / "licenses" / "inter-font" / "LICENSE.txt"));
    fs::remove_all(root);
}

void an_existing_tree_is_left_alone() {
    const std::string root = scratch("existing");
    fs::create_directories(fs::path(root) / "licenses");
    {
        std::ofstream file(fs::path(root) / "licenses" / "marker");
        file << "kept";
    }
    assert(tuxblox::ensureLicenseTree(root));
    assert(fs::exists(fs::path(root) / "licenses" / "marker"));
    fs::remove_all(root);
}

void an_unwritable_root_is_reported_not_thrown() {
    assert(!tuxblox::ensureLicenseTree("/proc/tuxblox-not-a-root"));
}

} // namespace

int main() {
    a_missing_tree_is_created();
    an_existing_tree_is_left_alone();
    an_unwritable_root_is_reported_not_thrown();
    return 0;
}
