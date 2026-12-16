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
#include "Settings.h"

namespace safefire
{
    // Each query is evaluated against the current actors. No saved relationship data.
    template <class Actor, class Ref, class Ordered>
    bool protect(Ref* sourceRef, Ref* targetRef, Actor* player, Ordered ordered, unsigned rules = allRules)
    {
        // An ActorHandle can resolve to a trap. Check both forms before even
        // reading the teammate bit, which lives outside TESObjectREFR.
        if (!player || !sourceRef || !targetRef || sourceRef == targetRef ||
            !sourceRef->IsActor() || !targetRef->IsActor()) {
            return false;
        }
        auto* source = static_cast<Actor*>(sourceRef);
        auto* target = static_cast<Actor*>(targetRef);
        const bool fromFollower = source != player && source->IsPlayerTeammate();
        const bool toFollower = target != player && target->IsPlayerTeammate();
        if (!fromFollower && !toFollower) {
            return false;
        }

        // Each hit belongs to exactly one direction, including follower pairs.
        const Rule direction = source == player ? playerToFollower :
            target == player ? followerToPlayer :
            fromFollower && toFollower ? followerToFollower :
            fromFollower ? followerToNPC : npcToFollower;
        if (!(rules & direction)) {
            return false;
        }

        const auto enemies = [](Actor* a, Actor* b) {
            return a->IsHostileToActor(b) || b->IsHostileToActor(a);
        };
        if (enemies(source, target)) {
            return false;
        }
        if (source != player && target != player &&
            (enemies(source, player) || enemies(target, player))) {
            return false;
        }
        return !(fromFollower && ordered(source, target));
    }

    // MagicItem::IsHostile tests the complete item, including mixed spells.
    template <class Item>
    bool hostile(const Item* item)
    {
        return item && item->IsHostile();
    }

    template <class Hit>
    void neutralize(Hit& hit)
    {
        // SE ProcessHit can recover a missing attacker from sourceRef's
        // ActorCause. Only detach the handles on this hit, never the source.
        hit.aggressor.reset();
        hit.sourceRef.reset();
        hit.totalDamage = hit.physicalDamage = hit.targetedLimbDamage = 0.0F;
        hit.resistedPhysicalDamage = hit.resistedTypedDamage = 0.0F;
        hit.reflectedDamage = hit.stagger = hit.pushBack = 0.0F;
        if (hostile(hit.criticalEffect)) {
            hit.criticalEffect = nullptr;
        }
        if (hostile(hit.attackDataSpell)) {
            hit.attackDataSpell = nullptr;
        }
        using Flag = typename Hit::Flag;
        hit.flags.reset(Flag::kCritical, Flag::kCriticalOnDeath, Flag::kFatal,
            Flag::kDismemberLimb, Flag::kExplodeLimb, Flag::kCrippleLimb,
            Flag::kDisarm, Flag::kDisableWeapon);
    }
}
