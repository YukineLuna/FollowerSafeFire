# FollowerSafeFire

[中文说明](README.zh-CN.md)

A lightweight, DLL-only SKSE plugin for **Skyrim Special Edition 1.5.97** that filters bidirectional friendly fire involving followers and teammates—covering melee attacks, projectiles, explosions, explosion knockdowns, and hostile spells.

No ESP, no Papyrus scripts, no save-file data. Safe to install or remove at any time.

## Requirements

- Skyrim Special Edition **1.5.97**
- [SKSE64](https://skse.silverlock.org/) 2.0.20
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444) (SE)
- *(Optional)* [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) 3 for in-game toggles

## Installation

Install with your mod manager (e.g. Mod Organizer 2 or Vortex) and enable it. The archive contains a single runtime file:

```text
SKSE/Plugins/FollowerSafeFire.dll
```

To uninstall, simply disable or remove the mod while the game is closed.

### Verifying Installation

Check `Documents/My Games/Skyrim Special Edition/SKSE/FollowerSafeFire.log` after launching the game:

- `FollowerSafeFire installation: complete` confirms all hooks were installed.
- `partial - see warnings` means one or more instruction checks failed; inspect the preceding warnings in the log.

During each session, the log records up to the first 10 filtered hits per category (`melee`, `projectile`, `explosion`, `magic`, `knockdown`) with `from`, `to`, and `item` FormIDs (`00000000` when unavailable).

## Configuration

### In-Game Menu (Optional)

With **SKSE Menu Framework 3** installed, open **FollowerSafeFire → Protection Rules** (or **FollowerSafeFire → 保护规则** in Chinese environments) in game. All five directions are enabled by default; uncheck any direction to restore vanilla behavior for it. Changes apply immediately to subsequent hits (existing hostility or already-active effects are not removed).

The menu supports both **English** and **Chinese** automatically: by default (`Auto`), it checks `[Fonts] EnableChinese` in `Data/SKSE/Plugins/SKSEMenuFramework.ini` so Chinese displays automatically when Chinese glyphs are enabled, while English setups never see missing-glyph boxes. You can also switch between `Auto`, `EN`, and `ZH` live inside the menu.

### INI File

Settings are stored globally per game setup (shared across saves) in `Data/SKSE/Plugins/FollowerSafeFire.ini`.

Under `[Protection]` (`1` = filter friendly fire, `0` = vanilla):

| Direction | INI Key | Default |
| --- | --- | --- |
| Player to Follower | `PlayerToFollower` | `1` |
| Follower to Player | `FollowerToPlayer` | `1` |
| Follower to Follower | `FollowerToFollower` | `1` |
| Follower to Friendly/Neutral NPC | `FollowerToNPC` | `1` |
| Friendly/Neutral NPC to Follower | `NPCToFollower` | `1` |

Under `[UI]`:

| Option | INI Key | Values | Default |
| --- | --- | --- | --- |
| Menu language | `Language` | `Auto`, `English`, `Chinese` | `Auto` |

When changed in game, the INI file is created automatically (in MO2, newly created files may appear in `Overwrite`). Without SKSE Menu Framework, the plugin still reads `FollowerSafeFire.ini` on startup—restart the game after manual edits.

## How It Works

- **Dynamic teammate check**: On every hit, both references are verified to be actors before checking `IsPlayerTeammate` (so modded teammates and animal companions with the teammate flag are supported, while non-actor sources such as traps are left untouched). If neither actor is a follower, vanilla behavior is preserved.
- **Pairwise hostility check**: Evaluates `IsHostileToActor` bidirectionally between attacker, target, and player. If any pair is hostile in either direction, vanilla combat resolution runs normally.
- **Player-ordered attacks**: When you use the vanilla follower command to order a follower to attack a target, that follower-target pair is exempted while the follower remains in combat with that target. Bystanders hit in the crossfire are still protected, and ordering a follower to target another follower or exiting combat/reloading clears or rejects the exemption appropriately.
- **Hit neutralization**: At the end of melee, projectile, and explosion `HitData` population, protected hits clear the aggressor and source handles, zero out damage/reflection/stagger/pushback, strip lethal/critical/dismember/disarm flags, and drop hostile attached spells while keeping the target, weapon, hit location, and attack type intact. Explosion knockdown force is filtered separately.
- **Hostile magic**: Checked via `MagicItem::IsHostile()` on the full spell/item. Purely beneficial spells (healing, buffs) pass through normally; mixed spells containing any hostile effect are blocked for protected targets.
- **Non-invasive**: Read-only with respect to factions, relationships, AI, health, and combat state. Writes nothing to save games.

## Scope & Limitations

- Self-targeted effects, environmental damage without an actor source, and already-active magic effects are left alone.
- Vanilla consequences of issuing an attack command (crime, bounty, combat initiation) remain handled by the game.
- Swing animations, projectile collisions, explosion visuals, and world physics are not suppressed.
- Scripted health damage, unflagged negative effects, or third-party mods that bypass vanilla hit/magic pipelines may not be covered.

## Building & Testing

Requires x64 MSVC, CMake 3.24+, and [CommonLibSSE NG v6.7.1](https://github.com/alandtse/CommonLibVR/tree/v6.7.1) (plus its dependencies via vcpkg or `CMAKE_PREFIX_PATH`).

Clone CommonLibSSE NG into `extern/CommonLibSSE-NG`, or point `-DCOMMONLIB_SOURCE=<path>` to an existing checkout (and optionally `-DCOMMONLIB_PREBUILT_DIR=<path>` for a matching prebuilt library):

```powershell
cmake -S . -B build/out -A x64 -DCOMMONLIB_SOURCE=<path-to-CommonLibSSE-NG>
cmake --build build/out --config Release --target FollowerSafeFire PolicyTest
ctest --test-dir build/out -C Release --output-on-failure
python tests/Query.py build/out/Release/FollowerSafeFire.dll
python tests/VerifySites.py <path-to-SkyrimSE.exe> <path-to-version-1-5-97-0.bin>
cmake --build build/out --config Release --target dist
```

The `dist` target writes release and source ZIP archives to `dist/`.

Offline tests verify the full 3-actor hostility/teammate policy matrix, INI/menu persistence, `HitData` neutralization, SKSE DLL exports/version gates, and the exact 1.5.97 instruction sites (the three `Populate` tail jumps from Address Library IDs `42832`, `42833`, `42835` to `42845`, favor-command `StartCombat` calls, explosion knockdown hook, and `MagicTarget` vtables).

## License

Licensed under **GPL-3.0-or-later**; see [COPYING](COPYING). Built with [CommonLibSSE NG v6.7.1](https://github.com/alandtse/CommonLibVR/tree/v6.7.1) and its upstream license terms.
