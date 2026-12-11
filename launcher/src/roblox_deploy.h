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
#include <atomic>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "lnk_resolver.h"

namespace tuxblox {

const char* robloxBinaryType(LaunchTarget target);

const char* robloxInstallerName(LaunchTarget target);

std::string normalizeChannel(const std::string& channel);

std::string fetchClientVersionJson(const std::string& binaryType, const std::string& channel,
                                    const std::atomic<bool>* cancel = nullptr);

std::string parseClientVersionHash(const std::string& json);

std::string parseClientVersionNumber(const std::string& json);

// fetches the raw DeployHistory.txt body for a channel.
std::string fetchDeployHistory(const std::string& channel, const std::atomic<bool>* cancel = nullptr);

std::string fetchText(const std::string& url, const std::atomic<bool>* cancel = nullptr);

std::optional<std::string> previousVersionFromDeployHistory(const std::string& deployHistoryText,
                                                              const std::string& binaryType,
                                                              const std::string& currentHash);

struct PackageEntry {
    std::string name;        // e.g. "RobloxApp.zip"
    std::string md5;         // hex, from the manifest
    uint64_t packedSize = 0;
    uint64_t unpackedSize = 0;
};

// Parses a raw {hash}-rbxPkgManifest.txt body: a version-marker first line,
// then groups of 4 lines (filename, MD5, packed size, unpacked size) until
// EOF. Throws std::runtime_error if the line count after the marker isn't
// a multiple of 4, or a size field isn't a valid integer.
std::vector<PackageEntry> parsePackageManifest(const std::string& manifestText);

// Well-known package -> relative-install-subdir mapping (empty string
// means "extract to the version's root directory"). Ported from the
// publicly documented RDD/Bloxstrap package-mapping convention -- NOT
// independently re-verified against a live Roblox deployment in this repo.
// Returns std::nullopt for anything not in this table -- callers must skip
// unknown packages with a visible warning rather than guessing a
// destination, since extracting to the wrong place could scatter files
// across the versions/ directory tree.
std::optional<std::string> packageInstallSubdir(const std::string& packageName, LaunchTarget target);

// Builds a package URL. The default channel is served from the mirror
// root, every other channel from channel/<name>/. Both known mirrors
// (setup.rbxcdn.com, setup-aws.rbxcdn.com) serve identical content, so
// callers retry with the alternate mirror on failure.
std::string setupCdnUrl(const std::string& mirrorHost, const std::string& channel,
                        const std::string& hash, const std::string& filename);

// The channel's DeployHistory.txt, split the same way as setupCdnUrl().
std::string deployHistoryUrl(const std::string& mirrorHost, const std::string& channel);

// Roblox's one open non-live channel. It carries a build that has been deployed but
// not released, and it answers only while there is one -- with nothing pending it
// refuses the request, which is the ordinary state rather than a fault.
const char* robloxPendingChannel();

// Roblox's released channel. Next and Previous are both defined against it rather than
// against whatever a person last typed, so neither depends on a field they cannot see.
const char* robloxDefaultChannel();

// The message a fetch throws when the server answered but not with success. Shared so
// the matchers below are checked against what is actually produced: these used to be
// written against a string the code never emitted, and matched nothing in the field.
std::string httpStatusErrorText(long httpCode, const std::string& url);

// True when an error from fetchClientVersionJson() is Roblox refusing the channel.
// For a channel somebody typed that means they cannot look it up; for the pending
// channel it means no build is upcoming, which is not a failure.
bool isNotAuthorized(const std::string& errorText);

// True when an error from a fetch is an HTTP 404. The version history answers that way
// when it holds no earlier build for an application, which is worth explaining rather
// than reporting as a failure.
bool isNotFound(const std::string& errorText);

// Where a build the pending channel named sits against the one that is live.
enum class PendingBuild { Newer, SameAsLive, OlderThanLive };

// Compares Roblox's four-field version strings numerically. A string that cannot be
// read compares as OlderThanLive, so a reply nobody can parse is never installed as
// though it were newer.
PendingBuild comparePendingToLive(const std::string& pendingVersion, const std::string& liveVersion);

// The channels to look for an unreleased build's files in, in order. Measured
// 2026-11-10: the live mirror root served the pending build's manifest while
// channel/zbeta/ refused it, so the root is where the files actually are and the
// channel path is a fallback against a future change in Roblox's layout. Whichever
// one answers is the channel the build is recorded under.
std::vector<std::string> pendingChannelsInOrder();

} // namespace tuxblox
