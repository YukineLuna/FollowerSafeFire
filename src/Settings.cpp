// SPDX-License-Identifier: GPL-3.0-or-later
#include "Settings.h"
#include <Windows.h>

namespace safefire
{
    namespace
    {
        constexpr wchar_t section[] = L"Protection";
        struct Option {
            Rule bit;
            const wchar_t* key;
            const char* label;
        };
        constexpr Option options[]{
            { playerToFollower, L"PlayerToFollower", "Player to Follower" },
            { followerToPlayer, L"FollowerToPlayer", "Follower to Player" },
            { followerToFollower, L"FollowerToFollower", "Follower to Follower" },
            { followerToNPC, L"FollowerToNPC", "Follower to Friendly/Neutral NPC" },
            { npcToFollower, L"NPCToFollower", "Friendly/Neutral NPC to Follower" }
        };
    }

    void Settings::load(const std::filesystem::path& path)
    {
        file = path;
        unsigned mask = 0;
        for (auto& option : options) {
            if (file.empty() || ::GetPrivateProfileIntW(section, option.key, 1, file.c_str())) {
                mask |= option.bit;
            }
        }
        enabled.store(mask, std::memory_order_relaxed);
        saveFailed = false;
    }

    void Settings::draw(Checkbox checkbox, Text text, Separator separator)
    {
        text("Check a direction to filter friendly fire. Changes apply immediately and save automatically.", nullptr);
        separator();
        auto mask = rules();
        for (auto& option : options) {
            if (option.bit == playerToFollower) text("Player & Followers", nullptr);
            if (option.bit == followerToNPC) {
                separator();
                text("Followers & Other NPCs", nullptr);
            }
            bool on = (mask & option.bit) != 0;
            if (checkbox(option.label, &on)) {
                mask = on ? mask | option.bit : mask & ~option.bit;
            }
        }
        if (mask != rules()) {
            enabled.store(mask, std::memory_order_relaxed);
            saveFailed = file.empty();
            for (auto& option : options) {
                if (saveFailed) break;
                saveFailed = !::WritePrivateProfileStringW(section, option.key,
                    (mask & option.bit) ? L"1" : L"0", file.c_str());
            }
        }
        separator();
        text("Already-hostile actors and player-ordered follower targets are never protected.", nullptr);
        if (saveFailed) text("Settings applied for this session, but failed to save to FollowerSafeFire.ini.", nullptr);
    }
}
