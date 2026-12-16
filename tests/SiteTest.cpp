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
// Offline discovery in a separate test process. Never invokes the game entry point.
#include <RE/Skyrim.h>
#include "Sites.h"
#include <cstdio>

int wmain(int argc, wchar_t** argv)
{
    if (argc != 3) {
        std::fprintf(stderr, "Usage: SiteTest SkyrimSE.exe version[lib]-*.bin\n");
        return 2;
    }
    if (!REL::Module::inject(std::filesystem::absolute(argv[1]).wstring())) {
        std::fprintf(stderr, "Unable to map executable\n");
        return 1;
    }
    const auto& module = REL::Module::get();
    const auto version = module.version();
    if (!REL::IDDB::inject(std::filesystem::absolute(argv[2]).wstring(), version)) {
        std::fprintf(stderr, "Unable to read matching address library\n");
        return 1;
    }
    try {
        const auto sites = safefire::locateSites();
        const auto base = module.base();
        std::printf("%s RVAs: %llX %llX %llX %llX %llX %llX %llX\n", version.string(".").c_str(),
            sites.commands[0] - base, sites.commands[1] - base, sites.melee - base, sites.projectile - base,
            sites.explosion - base, sites.character - base, sites.player - base);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
