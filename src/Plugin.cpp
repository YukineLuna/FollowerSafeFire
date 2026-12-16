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
#include <SKSE/SKSE.h>
#include "Policy.h"
#include "Sites.h"

#include <atomic>
#include <bit>
#include <Windows.h>
#include <exception>
#include <mutex>
#include <unordered_map>

namespace
{
    constexpr char name[] = "FollowerSafeFire";
    constexpr REL::Version version{ 1, 1, 0, 0 };

    bool supported(const SKSE::QueryInterface* skse)
    {
        const auto runtime = skse->RuntimeVersion();
        return !skse->IsEditor() && (runtime == SKSE::RUNTIME_SSE_1_5_97 ||
            (runtime.major() == 1 && runtime.minor() >= 6));
    }

    safefire::Settings settings;
    safefire::Settings::Checkbox checkbox;
    safefire::Settings::Text text;
    safefire::Settings::Separator separator;
    safefire::Settings::RadioButton radio;
    safefire::Settings::SameLine sameLine;

    void __stdcall drawSettings()
    {
        settings.draw(checkbox, text, separator, radio, sameLine);
    }

    void installSettings()
    {
        std::error_code error;
        auto path = std::filesystem::absolute(L"Data/SKSE/Plugins/FollowerSafeFire.ini", error);
        if (error) path.clear();
        error.clear();
        auto smfIni = std::filesystem::absolute(L"Data/SKSE/Plugins/SKSEMenuFramework.ini", error);
        if (error) smfIni.clear();
        settings.load(path, smfIni);
        using Register = void (*)(const char*, void (__stdcall*)());
        const auto module = ::GetModuleHandleW(L"SKSEMenuFramework.dll");
        if (module) {
            const auto add = std::bit_cast<Register>(::GetProcAddress(module, "AddSectionItem"));
            checkbox = std::bit_cast<decltype(checkbox)>(::GetProcAddress(module, "igCheckbox"));
            text = std::bit_cast<decltype(text)>(::GetProcAddress(module, "igTextUnformatted"));
            separator = std::bit_cast<decltype(separator)>(::GetProcAddress(module, "igSeparator"));
            radio = std::bit_cast<decltype(radio)>(::GetProcAddress(module, "igRadioButton_IntPtr"));
            sameLine = std::bit_cast<decltype(sameLine)>(::GetProcAddress(module, "igSameLine"));
            if (add && checkbox && text && separator) {
                add(settings.useChinese() ? "FollowerSafeFire/保护规则" : "FollowerSafeFire/Protection Rules",
                    drawSettings);
                SKSE::log::info("Registered SKSE Menu Framework protection rules ({})",
                    settings.useChinese() ? "zh" : "en");
                return;
            }
        }
        SKSE::log::warn("SKSE Menu Framework unavailable, using INI rules");
    }

    // Only the two StartCombat calls in the player's completed favor action
    // qualify. Neither crosshair picks nor ordinary AI target changes issue orders.
    struct Orders final : RE::BSTEventSink<RE::TESCombatEvent>
    {
        std::mutex lock;
        std::unordered_map<std::uint32_t, std::uint32_t> pairs;

        void record(RE::Actor* follower, RE::Actor* target)
        {
            const auto from = follower->GetHandle();
            const auto to = target->GetHandle();
            if (from && to) {
                std::scoped_lock guard(lock);
                pairs[from.native_handle()] = to.native_handle();
            }
        }

        bool matches(RE::Actor* from, RE::Actor* to)
        {
            if (!from->IsInCombat() || from->GetActorRuntimeData().currentCombatTarget.get().get() != to) {
                return false;
            }
            const auto key = from->GetHandle().native_handle();
            const auto value = to->GetHandle().native_handle();
            std::scoped_lock guard(lock);
            const auto it = pairs.find(key);
            return it != pairs.end() && it->second == value;
        }

        RE::BSEventNotifyControl ProcessEvent(const RE::TESCombatEvent* event,
            RE::BSTEventSource<RE::TESCombatEvent>*) override
        {
            if (event && event->actor && event->newState == RE::ACTOR_COMBAT_STATE::kNone) {
                const auto key = event->actor->GetHandle().native_handle();
                std::scoped_lock guard(lock);
                pairs.erase(key);
            }
            return RE::BSEventNotifyControl::kContinue;
        }
    } orders;

    bool protect(RE::TESObjectREFR* source, RE::TESObjectREFR* target)
    {
        return safefire::protect<RE::Actor>(source, target, RE::PlayerCharacter::GetSingleton(),
            [](auto* from, auto* to) { return orders.matches(from, to); }, settings.rules());
    }

    using Reference = RE::NiPointer<RE::TESObjectREFR>;

    // Keep the actual reference alive without assuming its type. The const
    // lookup also leaves the game's handle untouched on a failed lookup.
    Reference resolve(const RE::ObjectRefHandle& handle)
    {
        return handle.get();
    }

    Reference origin(RE::TESObjectREFR* ref)
    {
        if (!ref) {
            return {};
        }
        if (ref->IsActor()) {
            return Reference{ ref };
        }
        if (auto* explosion = ref->AsExplosion()) {
            if (auto owner = resolve(explosion->GetExplosionRuntimeData().actorOwner)) {
                return owner;
            }
        } else if (auto* projectile = ref->AsProjectile()) {
            auto shooter = resolve(projectile->GetProjectileRuntimeData().shooter);
            if (shooter && shooter->IsActor()) {
                return shooter;
            }
        }
        const auto* cause = ref->GetActorCause();
        return cause ? resolve(cause->actor) : Reference{};
    }

    // Bound logging per path so a concentration spell cannot flood the log.
    enum class Path { melee, projectile, explosion, magic };
    template <Path Kind>
    void trace(RE::TESObjectREFR* from, RE::TESObjectREFR* to, RE::FormID item = 0)
    {
        static std::atomic_uint count{};
        if (count.load(std::memory_order_relaxed) >= 10 ||
            count.fetch_add(1, std::memory_order_relaxed) >= 10) {
            return;
        }
        constexpr const char* labels[]{ "melee", "projectile", "explosion", "magic" };
        SKSE::log::info("Filtered {} from={:08X} to={:08X} item={:08X}",
            labels[static_cast<unsigned>(Kind)], from->GetFormID(), to->GetFormID(), item);
    }

    template <int Index>
    struct Command
    {
        static bool run(RE::Actor* from, RE::Actor* to, RE::CombatGroup* group)
        {
            const bool started = original(from, to, group);
            if (started && from && to && from->IsPlayerTeammate()) {
                orders.record(from, to);
            }
            return started;
        }
        static inline REL::Relocation<decltype(run)> original;

        static void install(std::uintptr_t address)
        {
            original = SKSE::GetTrampoline().write_call<5>(address, run);
        }
    };

    // The three Populate variants tail-jump to the same finalizer. Wrap just
    // these jumps, leaving other users of the finalizer and HitActor alone.
    template <Path Kind>
    struct Populate
    {
        static void finish(RE::HitData* data)
        {
            original(data);
            auto target = resolve(data->target);
            if (!target) {
                return;
            }
            auto from = resolve(data->aggressor);
            if constexpr (Kind != Path::melee) {
                if (!from && data->sourceRef) {
                    from = origin(resolve(data->sourceRef).get());
                }
            }
            if (protect(from.get(), target.get())) {
                trace<Kind>(from.get(), target.get(), data->weapon ? data->weapon->GetFormID() : 0);
                safefire::neutralize(*data);
            }
        }
        static inline REL::Relocation<decltype(finish)> original;

        static void install(std::uintptr_t address)
        {
            original = SKSE::GetTrampoline().write_branch<5>(address, finish);
        }
    };

    // Vtable slot 1 takes a MagicTarget subobject, not an Actor pointer.
    template <class Character>
    struct Magic
    {
        static bool add(RE::MagicTarget* target, RE::MagicTarget::AddTargetData& data)
        {
            if (safefire::hostile(data.magicItem) && data.caster) {
                auto from = origin(data.caster);
                auto* to = target->GetTargetStatsObject();
                if (protect(from.get(), to)) {
                    trace<Path::magic>(from.get(), to, data.magicItem->GetFormID());
                    return false;
                }
            }
            return original(target, data);
        }
        static inline REL::Relocation<decltype(add)> original;

        static void install(std::uintptr_t address)
        {
            REL::Relocation<std::uintptr_t> table{ address };
            original = table.write_vfunc(1, add);
        }
    };

    void install()
    {
        safefire::Sites sites;
        try {
            sites = safefire::locateSites();
        } catch (const std::exception& error) {
            SKSE::log::error("FollowerSafeFire disabled: {}. No hooks installed.", error.what());
            return;
        }
        const auto base = REL::Module::get().base();
        SKSE::log::info("Verified RVAs: commands={:X},{:X} melee={:X} projectile={:X} explosion={:X} magic={:X},{:X}",
            sites.commands[0] - base, sites.commands[1] - base, sites.melee - base, sites.projectile - base,
            sites.explosion - base, sites.character - base, sites.player - base);
        installSettings();
        SKSE::AllocTrampoline(128);
        RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESCombatEvent>(&orders);
        Command<0>::install(sites.commands[0]);
        Command<1>::install(sites.commands[1]);
        Populate<Path::melee>::install(sites.melee);
        Populate<Path::projectile>::install(sites.projectile);
        Populate<Path::explosion>::install(sites.explosion);
        Magic<RE::Character>::install(sites.character);
        Magic<RE::PlayerCharacter>::install(sites.player);
        SKSE::log::info("FollowerSafeFire installation: complete");
    }

    void message(SKSE::MessagingInterface::Message* msg)
    {
        if (msg->type == SKSE::MessagingInterface::kDataLoaded) {
            install();
        } else if (msg->type == SKSE::MessagingInterface::kPreLoadGame ||
                   msg->type == SKSE::MessagingInterface::kNewGame) {
            std::scoped_lock guard(orders.lock);
            orders.pairs.clear();
        }
    }
}

SKSE_PLUGIN_VERSION = [] {
    SKSE::PluginVersionData plugin;
    plugin.PluginName(name);
    plugin.AuthorName("YukineLuna");
    plugin.PluginVersion(version);
    plugin.UsesAddressLibrary();
    plugin.UsesUpdatedStructs();
    plugin.CompatibleVersions({ SKSE::RUNTIME_SSE_1_5_97 });
    return plugin;
}();

SKSE_EXPORT bool SKSEPlugin_Query(const SKSE::QueryInterface* skse, SKSE::PluginInfo* info)
{
    info->infoVersion = SKSE::PluginInfo::kVersion;
    info->name = name;
    info->version = version.pack();
    return supported(skse);
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* skse)
{
    if (!supported(skse)) return false;
    SKSE::Init(skse);
    SKSE::log::info("Runtime {} - dynamic hook discovery", skse->RuntimeVersion().string("."));
    return SKSE::GetMessagingInterface()->RegisterListener(message);
}
