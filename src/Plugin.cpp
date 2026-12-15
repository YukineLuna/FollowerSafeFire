// SPDX-License-Identifier: GPL-3.0-or-later
#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include "Policy.h"

#include <atomic>
#include <bit>
#include <Windows.h>
#include <cstring>
#include <mutex>
#include <unordered_map>

namespace
{
    constexpr char name[] = "FollowerSafeFire";
    constexpr REL::Version version{ 1, 0, 0, 0 };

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
    enum class Path { melee, projectile, explosion, magic, knockdown };
    template <Path Kind>
    void trace(RE::TESObjectREFR* from, RE::TESObjectREFR* to, RE::FormID item = 0)
    {
        static std::atomic_uint count{};
        if (count.load(std::memory_order_relaxed) >= 10 ||
            count.fetch_add(1, std::memory_order_relaxed) >= 10) {
            return;
        }
        constexpr const char* labels[]{ "melee", "projectile", "explosion", "magic", "knockdown" };
        SKSE::log::info("Filtered {} from={:08X} to={:08X} item={:08X}",
            labels[static_cast<unsigned>(Kind)], from->GetFormID(), to->GetFormID(), item);
    }

    template <bool Tail = false, class F>
    bool hook(std::uint64_t id, std::ptrdiff_t offset, std::uint64_t expected, F* replacement,
        REL::Relocation<F>& original)
    {
        REL::Relocation<std::uintptr_t> site{ REL::ID(id), offset };
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(site.address());
        std::int32_t rel;
        std::memcpy(&rel, bytes + 1, sizeof(rel));
        if (*bytes != (Tail ? 0xE9 : 0xE8) || site.address() + 5 + rel != REL::ID(expected).address()) {
            SKSE::log::warn("Skipped unexpected instruction at {}+{:X}", id, offset);
            return false;
        }
        if constexpr (Tail) {
            original = site.write_branch<5>(replacement);
        } else {
            original = site.write_call<5>(replacement);
        }
        return true;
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

        static void install()
        {
            REL::Relocation<std::uintptr_t> table{ Character::VTABLE[4] };
            original = table.write_vfunc(1, add);
        }
    };

    // The explosion's independent knockdown does not read HitData::stagger.
    using BlastForce = void(RE::Explosion*, RE::Actor*, float);
    REL::Relocation<BlastForce> knock;
    void blastForce(RE::Explosion* blast, RE::Actor* target, float strength)
    {
        auto from = origin(blast);
        if (protect(from.get(), target)) {
            trace<Path::knockdown>(from.get(), target);
            return;
        }
        knock(blast, target, strength);
    }

    void install()
    {
        installSettings();
        SKSE::AllocTrampoline(128);
        bool ok = true;
        RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESCombatEvent>(&orders);
        ok &= hook(36496, 0xF2, 37608, Command<0>::run, Command<0>::original);
        ok &= hook(36496, 0x10D, 37608, Command<1>::run, Command<1>::original);
        Magic<RE::Character>::install();
        Magic<RE::PlayerCharacter>::install();
        using Melee = Populate<Path::melee>;
        using Projectile = Populate<Path::projectile>;
        using Blast = Populate<Path::explosion>;
        ok &= hook<true>(42832, 0x396, 42845, Melee::finish, Melee::original);
        ok &= hook<true>(42833, 0x163, 42845, Projectile::finish, Projectile::original);
        ok &= hook<true>(42835, 0xD5, 42845, Blast::finish, Blast::original);
        ok &= hook(42677, 0x533, 42681, blastForce, knock);
        SKSE::log::info("FollowerSafeFire installation: {}", ok ? "complete" : "partial - see warnings");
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
    plugin.CompatibleVersions({ SKSE::RUNTIME_SSE_1_5_97 });
    return plugin;
}();

SKSE_EXPORT bool SKSEPlugin_Query(const SKSE::QueryInterface* skse, SKSE::PluginInfo* info)
{
    info->infoVersion = SKSE::PluginInfo::kVersion;
    info->name = name;
    info->version = version.pack();
    return !skse->IsEditor() && skse->RuntimeVersion() == SKSE::RUNTIME_SSE_1_5_97;
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* skse)
{
    SKSE::Init(skse);
    return SKSE::GetMessagingInterface()->RegisterListener(message);
}
