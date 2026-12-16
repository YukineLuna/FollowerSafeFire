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
