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

#pragma once
#include <string>

#include "ui_payload.h"

namespace tuxblox {

const char* const kPayloadMarkerName = ".payload";

// Empty on success or when the tree already matches, otherwise why not. Never throws.
std::string placeUiStack(const UiStackPayload& payload, const std::string& stackRoot);

} // namespace tuxblox
