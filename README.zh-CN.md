# 随从防误伤 FollowerSafeFire

[English](README.md)

轻量纯 SKSE 插件，用于过滤随从（队友）的双向友伤，覆盖近战、投射物、爆炸伤害和敌对魔法。自 1.1.0 起，爆炸的独立击倒由游戏处理，受保护的角色仍可能被炸倒。

无需 ESP、无需 Papyrus 脚本、不向存档写数据，可随时安全安装或卸载。

## 前置需求

- 同一 DLL 适用于 SE 1.5.97，并允许 AE / GOG 1.6 及后续 1.x 版本尝试加载。1.5.97 和 1.7.104 已通过离线定位验证，其他版本兼容性待验证。不支持 VR。
- 与游戏版本匹配的 [SKSE64](https://skse.silverlock.org/) 和 [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444)。1.7.104 需包含该版本 V5 地址库的安装包。
- *(可选)* [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) 3（用于游戏内菜单开关）

## 安装与验证

使用 MO2 / Vortex 等管理器安装并启用即可。安装包内包含插件 DLL 以及许可协议与说明文件：

```text
SKSE/Plugins/FollowerSafeFire.dll
LICENSE.txt
README.txt
```

关闭游戏后取消勾选或移除即可停用。

启动游戏后，可在系统文档目录的 `My Games/Skyrim Special Edition/SKSE/FollowerSafeFire.log` 中查看加载结果：

- `FollowerSafeFire installation: complete` 表示所有入口均已安装。
- 若出现 `FollowerSafeFire disabled`，该行会列出定位失败的原因。插件在写入前统一检查全部七处位置，失败时本次启动不安装任何钩子，也不注册设置菜单。其他插件提前替换相关调用或魔法虚表槽位也可能导致校验失败。

每次启动游戏后，日志会按近战（`melee`）、投射物（`projectile`）、爆炸（`explosion`）和魔法（`magic`）各记录前 10 次过滤。`from`、`to` 为双方引用的 FormID，`item` 为武器或魔法记录的 FormID（没有记录时为 `00000000`）。

## 配置说明

### 游戏内开关（可选）

安装 **SKSE Menu Framework 3** 后，可在游戏中打开 **FollowerSafeFire → 保护规则**（英文环境为 **FollowerSafeFire → Protection Rules**）。五项默认均勾选，勾选表示过滤该方向误伤，取消勾选则恢复原版处理。修改从下一次命中判定起立即生效，不会解除已有敌对或撤销已生效的法术。

菜单内置**中英双语自动识别**：默认（`Auto`）会检测 `Data/SKSE/Plugins/SKSEMenuFramework.ini` 中的 `[Fonts] EnableChinese`——开启中文字形时自动显示中文，英文环境则自动显示英文以避免乱码。也可在菜单内直接切换 `Auto / EN / ZH` 并实时生效。

### INI 配置

设置按游戏环境保存（所有存档共用），首次在菜单中修改时自动写入 `Data/SKSE/Plugins/FollowerSafeFire.ini`。

`[Protection]` 区段（`1` 开启，`0` 关闭）：

| 方向 | INI 键名 | 默认值 |
| --- | --- | --- |
| 玩家攻击随从 | `PlayerToFollower` | `1` |
| 随从攻击玩家 | `FollowerToPlayer` | `1` |
| 随从攻击其他随从 | `FollowerToFollower` | `1` |
| 随从攻击友好或中立 NPC | `FollowerToNPC` | `1` |
| 友好或中立 NPC 攻击随从 | `NPCToFollower` | `1` |

`[UI]` 区段：

| 选项 | INI 键名 | 可选值 | 默认值 |
| --- | --- | --- | --- |
| 菜单语言 | `Language` | `Auto`、`English`、`Chinese` | `Auto` |

使用 MO2 时，新生成的 INI 文件可能位于 `Overwrite` 中。未安装菜单框架时插件仍会读取该 INI，手动编辑后需重启游戏生效。

## 规则说明

- **实时队友判定**：先确认来源和目标均为角色（避免将木墙陷阱等非角色机关误判为角色），再实时读取双方的 `IsPlayerTeammate`（包含带队友标记的动物和 MOD 队友）。仅玩家本人不算随从；双方均无队友标记时沿用原版行为。
- **双向敌对判定**：在攻击者、受击者和玩家之间逐对双向查询 `IsHostileToActor`。任一方向已敌对时直接交由游戏原有逻辑处理。
- **随从攻击命令豁免**：玩家使用原版随从命令指定攻击目标时，记录原版成功进入战斗的随从和目标；仅在该随从仍在战斗且当前目标匹配时豁免。波及旁人仍受保护；退出战斗、读档或新游戏会清理命令记录。
- **物理与爆炸命中过滤**：在近战、投射物和爆炸的 `HitData` 填充结束时，清空本次命中的攻击者及备用来源句柄，归零本次命中的伤害、反伤、硬直、击退，清理致命/暴击/断肢/缴械等标记及敌对附加法术，同时保留受击目标、武器、命中位置和攻击类型。
- **魔法过滤**：按施法者和整条 `MagicItem::IsHostile()` 判断。纯治疗、增益正常生效；同时包含敌对与有益效果的混合法术会对受保护目标整条过滤。
- **无侵入设计**：只读阵营、战斗及关系数据，不修改好感、AI、生命值或战斗状态，不向存档写入任何数据。

## 范围与限制

- 自身效果、无法追溯施害者的环境伤害和已生效的持续效果保持原样。
- 原版随从命令本身触发的犯罪、赏金和战斗后果仍由游戏处理。
- 插件不取消挥击动作、弹道碰撞、爆炸画面或场景物理。
- 绕过原版命中/魔法管线的脚本扣血、未正确标记的负面效果或第三方自建命中可能不受保护。

## 游戏内验收建议

建议使用临时存档逐项观察血量、硬直、负面状态与 NPC 反应：

| 场景 | 预期 |
| --- | --- |
| 在深木据点触发木墙陷阱，让落尘效果波及附近弃誓者或随从 | 不崩溃，陷阱按原版生效，过滤日志中不应出现机关引用 `00098538` |
| 玩家对准非敌对随从近战、射箭或施放伤害法术 | 随从不掉血、不因该命中硬直或反击 |
| 友方爆炸波及非敌对随从 | 过滤命中伤害及敌对魔法，独立击倒仍可能触发 |
| 随从横扫波及玩家、其他随从或中立路人 | 旁人免受该次有害命中，原敌人正常受击 |
| 中立 NPC 误中随从，同时误中普通路人 | 仅保护随从 |
| 玩家命令随从攻击中立目标 | 原版处理指定目标，旁人仍受保护 |
| 另一方只对玩家或只对随从敌对 | 原版结算，解除敌对后重新判断 |
| 纯治疗、增益 | 照常生效 |
| 同时含敌对和有益效果的法术 | 对受保护者整条过滤 |
| 解散随从、切换存档 | 使用实时队友标记，旧命令不再豁免 |

## 构建与测试

使用 x64 MSVC、CMake 3.24+、[CommonLibSSE NG v6.7.1](https://github.com/alandtse/CommonLibVR/tree/v6.7.1) 和静态链接的 Microsoft Detours（vcpkg 包 `detours`，只使用其指令解码器）。依赖可通过 vcpkg 或 `CMAKE_PREFIX_PATH` 提供。

将 CommonLibSSE NG 克隆到 `extern/CommonLibSSE-NG`，或通过 `-DCOMMONLIB_SOURCE=<路径>` 指定本地源码目录（可选 `-DCOMMONLIB_PREBUILT_DIR=<路径>` 指向匹配工具链的预编译库）：

```powershell
cmake -S . -B build/out -A x64 -DCOMMONLIB_SOURCE=<CommonLibSSE-NG路径>
cmake --build build/out --config Release --target FollowerSafeFire PolicyTest SiteTest
ctest --test-dir build/out -C Release --output-on-failure
python tests/Query.py build/out/Release/FollowerSafeFire.dll
python tests/VerifySites.py <SE程序路径> <version-1-5-97-0.bin路径>
python tests/VerifySites.py <AE程序路径> <versionlib-1-7-104-0.bin路径>
cmake --build build/out --config Release --target dist
```

`dist` 目标会将发布压缩包写入 `dist/` 目录。

插件通过地址库取得函数入口，结合 x64 异常表确定函数边界，逐条解码并按目标定位两处 `StartCombat` 调用和三处 `Populate` 尾跳，另校验两张 `MagicTarget` 虚表。离线测试将定位结果与已验证的指令位置比较。其他版本可直接运行 `build/out/Release/SiteTest.exe <游戏程序> <对应地址库>` 检查定位。离线测试不涵盖游戏内行为和其他插件的运行时修改。

## 许可协议

Copyright (C) 2026 YukineLuna

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with this program. If not, see <https://www.gnu.org/licenses/>.

源码仓库：<https://github.com/YukineLuna/FollowerSafeFire>

本项目采用 **GPL-3.0-or-later**，详见 [COPYING](COPYING)（发布包内为 `LICENSE.txt`）。构建使用 [CommonLibSSE NG v6.7.1](https://github.com/alandtse/CommonLibVR/tree/v6.7.1)（GPL-3.0）及静态链接的 [Microsoft Detours](src/Detours-LICENSE.txt)（MIT）。
