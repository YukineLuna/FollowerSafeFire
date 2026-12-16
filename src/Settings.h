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
