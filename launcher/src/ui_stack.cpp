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

#include "ui_stack.h"

#include "atomic_dir.h"
#include "checksum.h"
#include "tar_extract.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>

#include <unistd.h>

namespace fs = std::filesystem;

namespace tuxblox {

namespace {

std::string readMarker(const fs::path& root) {
    std::ifstream in(root / kPayloadMarkerName, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void writeBlob(const fs::path& path, const unsigned char* data, size_t size) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
    out.close();
    if (!out) throw std::runtime_error("could not write " + path.string());
}

} // namespace

std::string placeUiStack(const UiStackPayload& payload, const std::string& stackRoot) {
    if (!payload.hasStack()) return "No interface libraries are built into this launcher.";
    if (!uiStackPayloadMatches(payload)) return "The interface libraries built into this launcher are corrupt.";

    const std::string digest = uiPayloadDigest(payload);
    if (readMarker(stackRoot) == digest) return std::string();

    // Pid-keyed because placement runs before the single-instance lock.
    const fs::path staging = stackRoot + ".incoming-" + std::to_string(getpid());
    const fs::path blob = staging.string() + ".blob";
    std::error_code ec;
    std::string failure;
    try {
        fs::remove_all(staging, ec);
        fs::create_directories(staging);
        writeBlob(blob, payload.stack, payload.stackSize);
        extractTarZst(blob.string(), staging.string());
        if (payload.hasUiBinary()) {
            writeBlob(blob, payload.uiBinary, payload.uiBinarySize);
            const fs::path libDir = staging / "lib" / "x86_64-linux-gnu";
            fs::create_directories(libDir);
            extractTarGz(blob.string(), libDir.string());
        }
        std::ofstream marker(staging / kPayloadMarkerName, std::ios::binary);
        marker << digest;
        marker.close();
        if (!marker) throw std::runtime_error("could not write the payload marker");
        failure = swapDirectoryInto(staging.string(), stackRoot);
    } catch (const std::exception& e) {
        failure = e.what();
    }
    fs::remove(blob, ec);
    fs::remove_all(staging, ec);
    // A concurrent placement may have landed the same payload first.
    if (!failure.empty() && readMarker(stackRoot) == digest) return std::string();
    return failure.empty() ? failure : "Could not place the interface libraries: " + failure;
}

} // namespace tuxblox
