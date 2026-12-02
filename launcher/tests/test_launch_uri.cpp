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

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

using namespace tuxblox;

namespace {

const char *kPlay =
    "roblox-player:1+launchmode:play+gameinfo:TICKET+launchtime:1764700000000"
    "+placelauncherurl:https%3A%2F%2Fwww.roblox.com%2FGame%2FPlaceLauncher.ashx%3Frequest%3DRequestGame"
    "+browsertrackerid:12345+robloxLocale:en_us+gameLocale:en_us+channel:";

std::string withChannel(const std::string &channel) {
    return std::string(kPlay) + channel;
}

void anEmptyTokenNamesTheDefault() {
    assert(channelsInLaunchUri(kPlay).empty());
    assert(channelsInLaunchUri("").empty());
    assert(channelsInLaunchUri("roblox-player:1+launchmode:play").empty());
}

void aNamedChannelIsRead() {
    assert(channelsInLaunchUri(withChannel("zcanary")) == std::vector<std::string>{"zcanary"});
    assert(channelsInLaunchUri("roblox-player:1+channel:ZLive+launchmode:play") ==
           std::vector<std::string>{"zlive"});
}

// placelauncherurl carries a whole URL, so a token is matched by where it starts, never by searching the text.
void aChannelInsideAnotherTokenIsNotRead() {
    const std::string uri = "roblox-player:1+placelauncherurl:https%3A%2F%2Fx.test%2Fchannel%3Azcanary+channel:";
    assert(channelsInLaunchUri(uri).empty());
}

// The reader took the first token while the rewrite replaced every one, so a URI carrying two read as harmless and launched unchanged.
void everyChannelTokenIsRead() {
    const std::string uri = "roblox-player:1+channel:+launchmode:play+channel:zcanary";
    assert(channelsInLaunchUri(uri) == std::vector<std::string>{"zcanary"});
    assert(channelsInLaunchUri("roblox-player:1+channel:zlive+channel:zcanary") ==
           (std::vector<std::string>{"zlive", "zcanary"}));
}

void aSecondTokenCannotHideBehindAnEmptyFirst() {
    const std::string uri = "roblox-player:1+channel:+launchmode:play+channel:zcanary";
    assert(requestedChannelChange(uri, "zlive") == "zcanary");
    assert(channelChangeDecision("block", requestedChannelChange(uri, "zlive"), "zlive") ==
           ChannelChange::Block);
    assert(channelChangeDecision("prompt", requestedChannelChange(uri, "zlive"), "zlive") ==
           ChannelChange::Prompt);
}

void tokensThatAllNameTheChannelInUseAskForNothing() {
    const std::string uri = "roblox-player:1+channel:zlive+channel:ZLIVE";
    assert(requestedChannelChange(uri, "zlive").empty());
    assert(requestedChannelChange(kPlay, "zlive").empty());
}

// Blocking has to leave no token saying otherwise, whichever one the client reads.
void rewritingNormalisesEveryToken() {
    const std::string uri = "roblox-player:1+channel:+launchmode:play+channel:zcanary";
    assert(withLaunchUriChannel(uri, "zlive") ==
           "roblox-player:1+channel:zlive+launchmode:play+channel:zlive");
}

void rewritingReplacesTheValue() {
    assert(withLaunchUriChannel(withChannel("zcanary"), "zlive") == withChannel("zlive"));
    assert(withLaunchUriChannel(withChannel("zcanary"), "") == withChannel(""));
}

void rewritingKeepsEveryOtherToken() {
    const std::string before = "roblox-player:1+channel:zcanary+launchmode:play+gameLocale:en_us";
    const std::string after = "roblox-player:1+channel:zlive+launchmode:play+gameLocale:en_us";
    assert(withLaunchUriChannel(before, "zlive") == after);
}

// Adding a token the URI never had would ask Roblox for something it did not.
void aUriWithNoChannelTokenIsLeftAlone() {
    const std::string uri = "roblox-player:1+launchmode:play";
    assert(withLaunchUriChannel(uri, "zlive") == uri);
}

void nothingAskedMeansNothingToDecide() {
    assert(channelChangeDecision("block", "", "zlive") == ChannelChange::Allow);
    assert(channelChangeDecision("prompt", "", "zlive") == ChannelChange::Allow);
}

void theChannelAlreadyInUseIsNotAChange() {
    assert(channelChangeDecision("block", "zlive", "zlive") == ChannelChange::Allow);
    assert(channelChangeDecision("prompt", "ZLive", "zlive") == ChannelChange::Allow);
}

void theSettingDecidesARealChange() {
    assert(channelChangeDecision("allow", "zcanary", "zlive") == ChannelChange::Allow);
    assert(channelChangeDecision("prompt", "zcanary", "zlive") == ChannelChange::Prompt);
    assert(channelChangeDecision("block", "zcanary", "zlive") == ChannelChange::Block);
}

// An install with nothing recorded yet has no channel to be moved away from.
void anUnknownCurrentChannelAllows() {
    assert(channelChangeDecision("block", "zcanary", "") == ChannelChange::Allow);
    assert(channelChangeDecision("prompt", "zcanary", "") == ChannelChange::Allow);
}

void anUnknownSettingAllows() {
    assert(channelChangeDecision("", "zcanary", "zlive") == ChannelChange::Allow);
    assert(channelChangeDecision("nonsense", "zcanary", "zlive") == ChannelChange::Allow);
}

} // namespace

int main() {
    anEmptyTokenNamesTheDefault();
    aNamedChannelIsRead();
    aChannelInsideAnotherTokenIsNotRead();
    everyChannelTokenIsRead();
    aSecondTokenCannotHideBehindAnEmptyFirst();
    tokensThatAllNameTheChannelInUseAskForNothing();
    rewritingNormalisesEveryToken();
    rewritingReplacesTheValue();
    rewritingKeepsEveryOtherToken();
    aUriWithNoChannelTokenIsLeftAlone();
    nothingAskedMeansNothingToDecide();
    theChannelAlreadyInUseIsNotAChange();
    theSettingDecidesARealChange();
    anUnknownCurrentChannelAllows();
    anUnknownSettingAllows();
    std::printf("launch_uri: all tests passed\n");
    return 0;
}
