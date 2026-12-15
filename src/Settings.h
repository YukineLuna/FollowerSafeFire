// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <atomic>
#include <filesystem>

namespace safefire
{
    enum Rule : unsigned {
        playerToFollower = 1, followerToPlayer = 2, followerToFollower = 4,
        followerToNPC = 8, npcToFollower = 16,
        allRules = playerToFollower | followerToPlayer | followerToFollower | followerToNPC | npcToFollower
    };

    class Settings
    {
    public:
        using Checkbox = bool (*)(const char*, bool*);
        using Text = void (*)(const char*, const char*);
        using Separator = void (*)();

        void load(const std::filesystem::path& path);
        void draw(Checkbox checkbox, Text text, Separator separator);
        unsigned rules() const { return enabled.load(std::memory_order_relaxed); }

    private:
        std::atomic_uint enabled{allRules};
        std::filesystem::path file;
        bool saveFailed = false;
    };
}
