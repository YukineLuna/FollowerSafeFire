// FollowerSafeFire - Friendly fire filter for Skyrim Special Edition
// Copyright (C) 2026 YukineLuna
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>

namespace safefire
{
    struct Sites
    {
        std::array<std::uintptr_t, 2> commands;
        std::uintptr_t melee;
        std::uintptr_t projectile;
        std::uintptr_t explosion;
        std::uintptr_t character;
        std::uintptr_t player;
    };

    // Read-only preflight. Throws with a diagnostic before any writes on failure.
    Sites locateSites();
}
