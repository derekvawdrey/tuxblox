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


#include "launch_uri.h"

#include <algorithm>
#include <cctype>
#include <vector>

namespace tuxblox {

namespace {

const char kToken[] = "channel:";
const size_t kTokenLength = sizeof(kToken) - 1;

std::string lowered(const std::string& text) {
    std::string out = text;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

std::vector<std::string> tokens(const std::string& uri) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= uri.size()) {
        const size_t plus = uri.find('+', start);
        if (plus == std::string::npos) {
            out.push_back(uri.substr(start));
            break;
        }
        out.push_back(uri.substr(start, plus - start));
        start = plus + 1;
    }
    return out;
}

bool isChannelToken(const std::string& token) {
    return lowered(token).compare(0, kTokenLength, kToken) == 0;
}

} // namespace

std::vector<std::string> channelsInLaunchUri(const std::string& uri) {
    std::vector<std::string> out;
    for (const std::string& token : tokens(uri)) {
        if (token.size() < kTokenLength || !isChannelToken(token)) continue;
        const std::string value = lowered(token.substr(kTokenLength));
        if (!value.empty()) out.push_back(value);
    }
    return out;
}

std::string requestedChannelChange(const std::string& uri, const std::string& currentChannel) {
    const std::string current = lowered(currentChannel);
    for (const std::string& channel : channelsInLaunchUri(uri)) {
        if (channel != current) return channel;
    }
    return std::string();
}

std::string withLaunchUriChannel(const std::string& uri, const std::string& channel) {
    std::vector<std::string> parts = tokens(uri);
    bool found = false;
    for (std::string& token : parts) {
        if (token.size() < kTokenLength || !isChannelToken(token)) continue;
        token = token.substr(0, kTokenLength) + channel;
        found = true;
    }
    if (!found) return uri;

    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i != 0) out += '+';
        out += parts[i];
    }
    return out;
}

ChannelChange channelChangeDecision(const std::string& setting, const std::string& uriChannel,
                                    const std::string& currentChannel) {
    if (uriChannel.empty() || currentChannel.empty()) return ChannelChange::Allow;
    if (lowered(uriChannel) == lowered(currentChannel)) return ChannelChange::Allow;
    if (setting == "block") return ChannelChange::Block;
    if (setting == "prompt") return ChannelChange::Prompt;
    return ChannelChange::Allow;
}

} // namespace tuxblox
