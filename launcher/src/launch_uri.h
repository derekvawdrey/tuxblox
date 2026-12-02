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
#include <vector>

namespace tuxblox {

enum class ChannelChange { Allow, Prompt, Block };

// Every channel a launch URI names, lowercased, dropping the empty ones that stand for the default. A URI may carry more than one and they need not agree, so a caller must weigh all of them: reading only the first is what lets a second slip past.
std::vector<std::string> channelsInLaunchUri(const std::string& uri);

// The channel a URI asks to move to, or empty when nothing it names differs from currentChannel.
std::string requestedChannelChange(const std::string& uri, const std::string& currentChannel);

// The same URI with its channel token set to `channel`. A URI carrying no channel token comes back unchanged.
std::string withLaunchUriChannel(const std::string& uri, const std::string& channel);

// What to do about a URI asking for `uriChannel` while `currentChannel` is what is installed. Allow whenever nothing is really being changed, so the caller has one question to ask.
ChannelChange channelChangeDecision(const std::string& setting, const std::string& uriChannel,
                                    const std::string& currentChannel);

} // namespace tuxblox
