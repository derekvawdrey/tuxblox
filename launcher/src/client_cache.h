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

#pragma once
#include <string>

namespace tuxblox {

// Roblox's own content store inside the install, sharded into hex folders.
std::string clientCachePath(const std::string& installDir);

// Zero for a path that is not there. Never throws: a file can go mid-walk.
unsigned long long measureClientCache(const std::string& path);

// Empties it, leaving the folder. Refuses any path that is not a cache.
bool clearClientCache(const std::string& path);

} // namespace tuxblox
