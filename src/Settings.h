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

    enum class Language : int {
        autoDetect = 0,
        english = 1,
        chinese = 2
    };

    class Settings
    {
    public:
        using Checkbox = bool (*)(const char*, bool*);
        using Text = void (*)(const char*, const char*);
        using Separator = void (*)();
        using RadioButton = bool (*)(const char*, int*, int);
        using SameLine = void (*)(float, float);

        void load(const std::filesystem::path& path, const std::filesystem::path& smfIni = {});
        void draw(Checkbox checkbox, Text text, Separator separator,
            RadioButton radio = nullptr, SameLine sameLine = nullptr);
        unsigned rules() const { return enabled.load(std::memory_order_relaxed); }
        Language language() const { return lang; }
        bool useChinese() const;

    private:
        std::atomic_uint enabled{allRules};
        std::filesystem::path file;
        Language lang = Language::autoDetect;
        bool detectedChinese = false;
        bool saveFailed = false;
    };
}
