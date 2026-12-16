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
#include "Settings.h"
#include <Windows.h>
#include <cwchar>
#include <iterator>

namespace safefire
{
    namespace
    {
        constexpr wchar_t protectionSection[] = L"Protection";
        constexpr wchar_t uiSection[] = L"UI";
        constexpr wchar_t languageKey[] = L"Language";

        struct Option {
            Rule bit;
            const wchar_t* key;
            const char* labelEn;
            const char* labelZh;
        };

        constexpr Option options[]{
            { playerToFollower, L"PlayerToFollower",
              "Player to Follower##PlayerToFollower",
              "玩家攻击随从##PlayerToFollower" },
            { followerToPlayer, L"FollowerToPlayer",
              "Follower to Player##FollowerToPlayer",
              "随从攻击玩家##FollowerToPlayer" },
            { followerToFollower, L"FollowerToFollower",
              "Follower to Follower##FollowerToFollower",
              "随从攻击其他随从##FollowerToFollower" },
            { followerToNPC, L"FollowerToNPC",
              "Follower to Friendly/Neutral NPC##FollowerToNPC",
              "随从攻击友好或中立 NPC##FollowerToNPC" },
            { npcToFollower, L"NPCToFollower",
              "Friendly/Neutral NPC to Follower##NPCToFollower",
              "友好或中立 NPC 攻击随从##NPCToFollower" }
        };

        struct Strings {
            const char* intro;
            const char* playerGroup;
            const char* npcGroup;
            const char* footer;
            const char* languageLabel;
            const char* saveFailed;
        };

        constexpr Strings englishStrings{
            "Check a direction to filter friendly fire. Changes apply immediately and save automatically.",
            "Player & Followers",
            "Followers & Other NPCs",
            "Already-hostile actors and player-ordered follower targets are never protected.",
            "Language:",
            "Settings applied for this session, but failed to save to FollowerSafeFire.ini."
        };

        constexpr Strings chineseStrings{
            "勾选以过滤该方向的误伤。修改立即生效并自动保存。",
            "玩家与随从",
            "随从与其他 NPC",
            "已敌对的双方和玩家命令随从攻击的目标不受保护。",
            "界面语言：",
            "设置已生效，但无法保存到 FollowerSafeFire.ini。"
        };

        bool detectChineseFont(const std::filesystem::path& smfIni)
        {
            if (smfIni.empty()) {
                return false;
            }
            wchar_t buf[32]{};
            ::GetPrivateProfileStringW(L"Fonts", L"EnableChinese", L"", buf,
                static_cast<DWORD>(std::size(buf)), smfIni.c_str());
            return ::_wcsicmp(buf, L"true") == 0 || ::_wcsicmp(buf, L"1") == 0;
        }

        Language parseLanguage(const wchar_t* value)
        {
            if (::_wcsicmp(value, L"en") == 0 || ::_wcsicmp(value, L"english") == 0) {
                return Language::english;
            }
            if (::_wcsicmp(value, L"zh") == 0 || ::_wcsicmp(value, L"zh-cn") == 0 ||
                ::_wcsicmp(value, L"chinese") == 0) {
                return Language::chinese;
            }
            return Language::autoDetect;
        }

        const wchar_t* formatLanguage(Language lang)
        {
            switch (lang) {
            case Language::english:
                return L"English";
            case Language::chinese:
                return L"Chinese";
            default:
                return L"Auto";
            }
        }
    }

    void Settings::load(const std::filesystem::path& path, const std::filesystem::path& smfIni)
    {
        file = path;
        unsigned mask = 0;
        for (auto& option : options) {
            if (file.empty() || ::GetPrivateProfileIntW(protectionSection, option.key, 1, file.c_str())) {
                mask |= option.bit;
            }
        }
        enabled.store(mask, std::memory_order_relaxed);
        detectedChinese = detectChineseFont(smfIni);
        lang = Language::autoDetect;
        if (!file.empty()) {
            wchar_t buf[32]{};
            ::GetPrivateProfileStringW(uiSection, languageKey, L"Auto", buf,
                static_cast<DWORD>(std::size(buf)), file.c_str());
            lang = parseLanguage(buf);
        }
        saveFailed = false;
    }

    bool Settings::useChinese() const
    {
        if (lang == Language::chinese) {
            return true;
        }
        if (lang == Language::english) {
            return false;
        }
        return detectedChinese;
    }

    void Settings::draw(Checkbox checkbox, Text text, Separator separator,
        RadioButton radio, SameLine sameLine)
    {
        const bool zh = useChinese();
        const Strings& str = zh ? chineseStrings : englishStrings;

        text(str.intro, nullptr);
        separator();
        auto mask = rules();
        for (auto& option : options) {
            if (option.bit == playerToFollower) text(str.playerGroup, nullptr);
            if (option.bit == followerToNPC) {
                separator();
                text(str.npcGroup, nullptr);
            }
            bool on = (mask & option.bit) != 0;
            if (checkbox(zh ? option.labelZh : option.labelEn, &on)) {
                mask = on ? mask | option.bit : mask & ~option.bit;
            }
        }

        auto nextLang = lang;
        if (radio && sameLine) {
            separator();
            text(str.languageLabel, nullptr);
            int choice = static_cast<int>(nextLang);
            sameLine(0.0F, -1.0F);
            radio("Auto##LangAuto", &choice, static_cast<int>(Language::autoDetect));
            sameLine(0.0F, -1.0F);
            radio("EN##LangEN", &choice, static_cast<int>(Language::english));
            sameLine(0.0F, -1.0F);
            radio("ZH##LangZH", &choice, static_cast<int>(Language::chinese));
            if (choice >= static_cast<int>(Language::autoDetect) &&
                choice <= static_cast<int>(Language::chinese)) {
                nextLang = static_cast<Language>(choice);
            }
        }

        if (mask != rules() || nextLang != lang) {
            enabled.store(mask, std::memory_order_relaxed);
            lang = nextLang;
            saveFailed = file.empty();
            for (auto& option : options) {
                if (saveFailed) break;
                saveFailed = !::WritePrivateProfileStringW(protectionSection, option.key,
                    (mask & option.bit) ? L"1" : L"0", file.c_str());
            }
            if (!saveFailed) {
                saveFailed = !::WritePrivateProfileStringW(uiSection, languageKey,
                    formatLanguage(lang), file.c_str());
            }
        }

        separator();
        text(str.footer, nullptr);
        if (saveFailed) text(str.saveFailed, nullptr);
    }
}
