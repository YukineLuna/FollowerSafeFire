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
#include <RE/Skyrim.h>
#include "Policy.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>

struct Actor {
    int id;
    bool teammate = false;
    unsigned hostile = 0;
    bool isActor = true;
    mutable unsigned actorQueries = 0;
    bool IsActor() const { return isActor; }
    bool IsPlayerTeammate() const { ++actorQueries; return teammate; }
    bool IsHostileToActor(const Actor* other) const {
        ++actorQueries;
        return (hostile & (1u << other->id)) != 0;
    }
};

struct Spell {
    int hostileCount;
    bool IsHostile() const { return hostileCount > 0; }
};

// Use inert handles and spell records without invoking the game's handle manager.
struct Probe {
    using Flag = RE::HitData::Flag;
    decltype(RE::HitData::flags) flags{};
    std::optional<int> aggressor{1}, sourceRef{2}, target{3};
    float totalDamage{1}, physicalDamage{2}, targetedLimbDamage{3};
    float resistedPhysicalDamage{4}, resistedTypedDamage{5};
    float reflectedDamage{6}, stagger{7}, pushBack{8};
    Spell* criticalEffect{};
    Spell* attackDataSpell{};
};

int count;
void check(bool ok, int line) {
    ++count;
    if (!ok) {
        std::fprintf(stderr, "Failure at line %d, case %d\n", line, count);
        std::exit(1);
    }
}
#define CHECK(x) check((x), __LINE__)

int main()
{
    Actor p{0}, a{1}, b{2}, other{3};
    Actor* commanded = nullptr;
    auto order = [&](Actor* from, Actor* to) { return from == &a && to == commanded; };
    auto block = [&](Actor* x, Actor* y) { return safefire::protect(x, y, &p, order); };

    // Deepwood Redoubt: the dust explosion's owner resolved to TrapWallWood.
    // Simulate unrelated memory that would look like the teammate bit.
    Actor trap{4, true, 0, false};
    CHECK(!block(&trap, &other));
    CHECK(!block(&other, &trap));
    CHECK(!block(&trap, &p));
    a.teammate = true;
    CHECK(!block(&trap, &a) && !block(&a, &trap));
    CHECK(trap.actorQueries == 0 && other.actorQueries == 0 && a.actorQueries == 0);

    // Enumerate all follower flags and all six directed relations between three actors.
    for (unsigned mask = 0; mask < 256; ++mask) {
        a.teammate = mask & 1;
        b.teammate = mask & 2;
        p.hostile = ((mask >> 2) & 3) << 1;
        a.hostile = ((mask >> 4) & 1) | ((mask >> 3) & 4);
        b.hostile = (mask >> 6) & 3;
        const bool safe = mask > 0 && mask < 4;
        CHECK(block(&a, &b) == safe);
        CHECK(block(&b, &a) == safe);
        CHECK(block(&p, &a) == ((mask & 0x15) == 1));
        CHECK(block(&a, &p) == ((mask & 0x15) == 1));
        CHECK(block(&a, &a) == false);
        CHECK(!block(nullptr, &a) && !block(&b, nullptr));
    }
    p.hostile = a.hostile = b.hostile = 0;
    a.teammate = true;
    b.teammate = false;
    commanded = &b;
    CHECK(!block(&a, &b));
    CHECK(block(&b, &a));
    CHECK(block(&a, &other));
    CHECK(block(&p, &a));
    commanded = nullptr;
    CHECK(block(&a, &b));
    b.hostile = 1;
    CHECK(!block(&a, &b));
    b.hostile = 0;
    CHECK(block(&a, &b));
    a.teammate = false;
    CHECK(!block(&a, &b));
    CHECK(!safefire::protect(&a, &b, static_cast<Actor*>(nullptr), order));
    // Simulate checkbox changes, including transitions that flip several rules.
    const auto ini = std::filesystem::absolute("FollowerSafeFire-test.ini");
    CHECK(!std::filesystem::exists(ini));
    safefire::Settings settings;
    settings.load(ini);
    CHECK(settings.rules() == 31);
    a.teammate = b.teammate = true;
    static unsigned desired, indexInMenu;
    static bool failed;
    auto click = [](const char*, bool* checked) {
        const bool next = (desired & (1u << indexInMenu++)) != 0;
        const bool changed = *checked != next;
        *checked = next;
        return changed;
    };
    auto label = [](const char* line, const char*) {
        if (std::string_view(line).find("FollowerSafeFire.ini") != std::string_view::npos) failed = true;
    };
    for (desired = 0; desired < 32; ++desired) {
        indexInMenu = 0;
        settings.draw(click, label, [] {});
        CHECK(!failed && indexInMenu == 5 && settings.rules() == desired);
        safefire::Settings reloaded;
        reloaded.load(ini);
        CHECK(reloaded.rules() == desired);
        auto live = [&](Actor* x, Actor* y) {
            return safefire::protect(x, y, &p, order, settings.rules());
        };
        CHECK(live(&p, &a) == bool(desired & 1));
        CHECK(live(&a, &p) == bool(desired & 2));
        CHECK(live(&a, &b) == bool(desired & 4));
        CHECK(live(&b, &a) == bool(desired & 4));
        CHECK(live(&a, &other) == bool(desired & 8));
        CHECK(live(&other, &a) == bool(desired & 16));
        CHECK(!live(&p, &other) && !live(&other, &p));
        commanded = &other;
        CHECK(!live(&a, &other));
        commanded = nullptr;
        other.hostile = 1;
        CHECK(!live(&a, &other) && !live(&other, &a));
        other.hostile = 0;
    }
    CHECK(std::filesystem::remove(ini));
    // Verify SMF font auto-detection and manual language switching/persistence.
    const auto smfIni = std::filesystem::absolute("SMF-test.ini");
    {
        std::ofstream out(smfIni);
        out << "[Fonts]\nEnableChinese = true\n";
    }
    settings.load(ini, smfIni);
    CHECK(settings.language() == safefire::Language::autoDetect && settings.useChinese());
    static int desiredLang;
    static bool sawZh, sawEn;
    auto pickLang = [](const char*, int* value, int option) {
        if (option == desiredLang) {
            const bool changed = *value != option;
            *value = option;
            return changed;
        }
        return false;
    };
    auto trackText = [](const char* line, const char*) {
        std::string_view sv(line);
        if (sv.find("玩家与随从") != std::string_view::npos) sawZh = true;
        if (sv.find("Player & Followers") != std::string_view::npos) sawEn = true;
        if (sv.find("FollowerSafeFire.ini") != std::string_view::npos) failed = true;
    };
    desired = 31;
    desiredLang = static_cast<int>(safefire::Language::english);
    indexInMenu = 0; sawZh = sawEn = failed = false;
    settings.draw(click, trackText, [] {}, pickLang, [](float, float) {});
    CHECK(sawZh && !sawEn && !failed && settings.language() == safefire::Language::english && !settings.useChinese());
    {
        safefire::Settings reloaded;
        reloaded.load(ini, smfIni);
        CHECK(reloaded.language() == safefire::Language::english && !reloaded.useChinese());
    }
    indexInMenu = 0; sawZh = sawEn = false;
    settings.draw(click, trackText, [] {}, pickLang, [](float, float) {});
    CHECK(!sawZh && sawEn);
    {
        std::ofstream out(smfIni);
        out << "[Fonts]\nEnableChinese = false\n";
    }
    {
        safefire::Settings autoEn;
        autoEn.load({}, smfIni);
        CHECK(autoEn.language() == safefire::Language::autoDetect && !autoEn.useChinese());
    }
    desiredLang = static_cast<int>(safefire::Language::chinese);
    indexInMenu = 0;
    settings.load(ini, smfIni);
    settings.draw(click, trackText, [] {}, pickLang, [](float, float) {});
    CHECK(settings.language() == safefire::Language::chinese && settings.useChinese());
    {
        safefire::Settings reloaded;
        reloaded.load(ini, smfIni);
        CHECK(reloaded.language() == safefire::Language::chinese && reloaded.useChinese());
    }
    CHECK(std::filesystem::remove(ini));
    CHECK(std::filesystem::remove(smfIni));

    failed = false;
    settings.load({});
    desired = indexInMenu = 0;
    settings.draw(click, label, [] {});
    CHECK(failed && settings.rules() == 0);
    Spell benign{0}, mixed{1}, hostile{2};
    CHECK(!safefire::hostile<Spell>(nullptr));
    CHECK(!safefire::hostile(&benign));
    CHECK(safefire::hostile(&mixed));
    CHECK(safefire::hostile(&hostile));
    using Flag = RE::HitData::Flag;
    for (auto type : {Flag::kMeleeAttack, Flag::kBash, Flag::kExplosion, Flag::kLeftHand}) {
        for (auto* attachment : {&benign, &mixed, &hostile, static_cast<Spell*>(nullptr)}) {
            Probe hit;
            hit.flags.set(type, Flag::kBlocked, Flag::kFatal, Flag::kCritical, Flag::kCriticalOnDeath,
                Flag::kDismemberLimb, Flag::kExplodeLimb, Flag::kCrippleLimb, Flag::kDisarm, Flag::kDisableWeapon);
            hit.criticalEffect = hit.attackDataSpell = attachment;
            for (int pass = 0; pass < 2; ++pass) {
                safefire::neutralize(hit);
                CHECK(!hit.aggressor && !hit.sourceRef && hit.target == 3);
                CHECK(!hit.totalDamage && !hit.physicalDamage && !hit.targetedLimbDamage);
                CHECK(!hit.resistedPhysicalDamage && !hit.resistedTypedDamage);
                CHECK(!hit.reflectedDamage && !hit.stagger && !hit.pushBack);
                CHECK(hit.flags.underlying() == (static_cast<unsigned>(type) | 1u));
                CHECK(hit.criticalEffect == (attachment == &benign ? attachment : nullptr));
                CHECK(hit.attackDataSpell == hit.criticalEffect);
            }
        }
    }
    RE::HitData native{};
    native.flags.set(Flag::kPowerAttack, Flag::kFatal);
    native.totalDamage = native.stagger = 20;
    native.hitPosition.x = 123;
    safefire::neutralize(native);
    CHECK(native.flags.get() == Flag::kPowerAttack);
    CHECK(native.totalDamage == 0 && native.stagger == 0 && native.hitPosition.x == 123);
    std::printf("%d checks passed\n", count);
}
