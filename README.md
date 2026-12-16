# FollowerSafeFire

[中文说明](README.zh-CN.md)

A lightweight, DLL-only SKSE plugin that filters friendly fire involving followers and teammates across melee, projectiles, explosion damage, and hostile magic. Starting with 1.1.0, the game handles independent explosion knockdown. Protected actors can still be knocked down.

No ESP, no Papyrus scripts, no save-file data. Safe to install or remove at any time.

## Requirements

- One DLL for SE 1.5.97 and experimental support for AE / GOG 1.6 and later 1.x runtimes. Hook discovery has been verified offline on 1.5.97 and 1.7.104. Other builds remain unverified. VR is unsupported.
- Matching versions of [SKSE64](https://skse.silverlock.org/) and [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444). For 1.7.104, use the package containing the matching V5 database.
- *(Optional)* [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) 3 for in-game toggles

## Installation

Install with your mod manager (e.g. Mod Organizer 2 or Vortex) and enable it. The archive contains the plugin DLL along with license and documentation files:

```text
SKSE/Plugins/FollowerSafeFire.dll
LICENSE.txt
README.txt
```

To uninstall, simply disable or remove the mod while the game is closed.

### Verifying Installation

Check `Documents/My Games/Skyrim Special Edition/SKSE/FollowerSafeFire.log` after launching the game:

- `FollowerSafeFire installation: complete` confirms all hooks were installed.
- `FollowerSafeFire disabled` gives the reason discovery failed. All seven sites must pass before the plugin installs any hooks or registers its menu. An earlier plugin that replaces a required branch or magic slot can cause this check to fail.

During each session, the log records up to the first 10 filtered hits per category (`melee`, `projectile`, `explosion`, `magic`) with `from`, `to`, and `item` FormIDs (`00000000` when unavailable).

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
- **Hit neutralization**: At the end of melee, projectile, and explosion `HitData` population, protected hits clear the aggressor and source handles, zero out damage/reflection/stagger/pushback, strip lethal/critical/dismember/disarm flags, and drop hostile attached spells while keeping the target, weapon, hit location, and attack type intact.
- **Hostile magic**: Checked via `MagicItem::IsHostile()` on the full spell/item. Purely beneficial spells (healing, buffs) pass through normally; mixed spells containing any hostile effect are blocked for protected targets.
- **Non-invasive**: Read-only with respect to factions, relationships, AI, health, and combat state. Writes nothing to save games.

## Scope & Limitations

- Self-targeted effects, environmental damage without an actor source, and already-active magic effects are left alone.
- Vanilla consequences of issuing an attack command (crime, bounty, combat initiation) remain handled by the game.
- Swing animations, projectile collisions, explosion visuals, and world physics are not suppressed.
- Scripted health damage, unflagged negative effects, or third-party mods that bypass vanilla hit/magic pipelines may not be covered.

## Building & Testing

Requires x64 MSVC, CMake 3.24+, [CommonLibSSE NG v6.7.1](https://github.com/alandtse/CommonLibVR/tree/v6.7.1), and static Microsoft Detours (vcpkg package `detours`, instruction decoder only). Supply dependencies via vcpkg or `CMAKE_PREFIX_PATH`.

Clone CommonLibSSE NG into `extern/CommonLibSSE-NG`, or point `-DCOMMONLIB_SOURCE=<path>` to an existing checkout (and optionally `-DCOMMONLIB_PREBUILT_DIR=<path>` for a matching prebuilt library):

```powershell
cmake -S . -B build/out -A x64 -DCOMMONLIB_SOURCE=<path-to-CommonLibSSE-NG>
cmake --build build/out --config Release --target FollowerSafeFire PolicyTest SiteTest
ctest --test-dir build/out -C Release --output-on-failure
python tests/Query.py build/out/Release/FollowerSafeFire.dll
python tests/VerifySites.py <SE-executable> <path-to-version-1-5-97-0.bin>
python tests/VerifySites.py <AE-executable> <path-to-versionlib-1-7-104-0.bin>
cmake --build build/out --config Release --target dist
```

The `dist` target writes the release ZIP archive to `dist/`.

The plugin resolves function entries through Address Library, uses x64 unwind records for function boundaries, and decodes instructions to find two `StartCombat` calls and three `Populate` tail jumps by destination. It also verifies both `MagicTarget` vtables. The offline tests compare the compiled locator against known sites. Run `build/out/Release/SiteTest.exe <executable> <address-library>` to check discovery on other builds. In-game behavior and runtime changes by other plugins require separate testing.

## License

Copyright (C) 2026 YukineLuna

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with this program. If not, see <https://www.gnu.org/licenses/>.

Source code: <https://github.com/YukineLuna/FollowerSafeFire>

Licensed under **GPL-3.0-or-later**; see [COPYING](COPYING) (`LICENSE.txt` in release archives). Built with [CommonLibSSE NG v6.7.1](https://github.com/alandtse/CommonLibVR/tree/v6.7.1) (GPL-3.0) and static [Microsoft Detours](src/Detours-LICENSE.txt) (MIT).
