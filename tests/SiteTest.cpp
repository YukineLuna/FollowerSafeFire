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
