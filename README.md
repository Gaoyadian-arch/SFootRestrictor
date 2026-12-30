# SFootRestrictor

An SKSE64 plugin for Skyrim Special Edition. During SexLab scenes, it detects female actors wearing foot-slot armor and clamps the feet's local pitch (Euler X) to a minimum derived from heel height; pitch above that minimum follows the animation, while toe bones keep the original full-rotation capture/restore behavior.

SFootRestrictor is an independent work inspired by the original OFootBlock concept by Shyuecc. It is not a migration or improvement of OFootBlock, but a similar implementation for SexLab; the two share the basic idea, and their implementation and technical design are not completely identical.

This mod does NOT freeze the foot bones; it only restricts their pitch and can dynamically adapt the limit to heel height. The toe bones are an exception: they keep the original full-rotation capture/restore behavior.

> 这是一个用于 Skyrim Special Edition 的 SKSE64 插件。在 SexLab 场景进行期间，它会检测脚部装备槽中穿着护甲的女性角色，并根据鞋跟高度为脚部骨骼的局部 pitch（欧拉 X 分量）设定下限；高于下限的 pitch 跟随动画，脚趾骨骼仍保持原来的完整旋转捕获/恢复逻辑。
>
> 本项目是受 Shyuecc 原版 OFootBlock 概念启发的独立作品。它并非 OFootBlock 的迁移或改进，而是面向 SexLab 的相似实现；两者共享基本思路，具体实现和技术设计并不完全相同。
>
> 本模组不会冻结脚部骨骼，只限制其 pitch，并能根据鞋跟高度动态调整这一限制。脚趾骨骼是例外：仍保持原有的完整旋转捕获/恢复逻辑。

## Requirements

- Skyrim Special Edition **1.5.97** (the version used for development and testing). The DLL is built with CommonLibSSE-NG using the Address Library and no engine struct layouts, and ships as a DLL-only SKSE plugin with no ESP or Papyrus scripts, so other Skyrim SE/AE versions supported by the installed CommonLibSSE-NG build, Address Library, and SexLab may also work; other versions have not been tested.
- SKSE64.
- Address Library for SKSE Plugins.
- SexLab Framework / SexLab P+ (developed and tested with SexLab P+ V2.17.1 NG; listens directly in C++ to SexLab's `AnimationStart` / `AnimationEnd` ModEvents from `sslThreadController` / `sslThreadModel`).
- SKSE Menu Framework (optional; soft dependency that adds an in-game `SFootRestrictor` → `Settings` menu to toggle `Enable Hotkey` and choose among the 3 foot restrictor mechanisms, persisted to `Data/SKSE/Plugins/SFootRestrictor.json`).
- RaceMenu / SKEE and a heel-height provider such as Heels Fix (optional; supplies the `"NPC"`/`"internal"` height offset. Without them the height is treated as 0).

## Compatibility

The old `OFootBlock` (for OStim) and `SFootRestrictor` (for SexLab) can coexist. `SFootRestrictor` is a DLL-only SKSE plugin with no ESP or Papyrus scripts, keeps independent scene state, and an actor cannot be in an OStim and a SexLab scene at the same time, so each plugin only affects actors from its own framework's scenes. Both install their hooks on the same three vtable slots through the normal `write_vfunc` chain. Since both use the default Left Shift + F6 chord, pressing it toggles both plugins together, which is expected.

## Installation

1. Install with a mod manager such as Mod Organizer 2, or copy the contents of `data/` into the game's `Data` directory manually.
2. The mod layout inside the game's `Data` directory should be:

   ```text
   SKSE/
     Plugins/
       SFootRestrictor.dll
   ```

3. Enable the mod and its required dependencies in your mod manager (no ESP plugin needs to be activated). If upgrading from an older version, remove the obsolete `SFootRestrictor.esp` and `Scripts/SFootRestrictorQuest.pex`.

## Usage and Behavior

- Foot correction is enabled by default. Press **Left Shift + F6** together (hold one key, then press the other; either order works) to toggle the global switch. The current key codes are `42` (Left Shift) and `64` (F6) in `input.SetToggleKeys(42, 64)` in `src/Main.cpp` (Skyrim input event IDs / DIK scan codes; rebuild after changing them).
- Only female actors are handled by design; `ActorCheckUtils::RegisterSceneActor` ignores non-female actors.
- SexLab scenes are tracked purely in C++ by listening to `SKSE::ModCallbackEvent` for SexLab's `"AnimationStart"` and `"AnimationEnd"` events and validating that `sender` is a SexLab thread quest (`sslThreadController` / `sslThreadModel`).
- On `"AnimationStart"`, scene actors are read synchronously from `::Positions_var` on SexLab 1.6x, or queried via `GetPositions()` through the Papyrus VM on SexLab P+ (marshaled back to the main thread with a per-thread sequence guard against stale callbacks).
- On `"AnimationEnd"`, the thread's actors are unregistered and foot bones are released when the last associated thread ends.
- Only registered scene actors wearing foot-slot armor have their foot pitch clamped to a height-derived minimum (toe bones keep full-rotation freezing); pitch above the minimum follows the animation. The minimum is `min(asin(heelHeight / 15.0) + 30°, 90°)` (foot length is fixed at `15.0`).
- If an actor equips or unequips foot-slot gear during a scene, the `TESEquipEvent` listener updates its state.
- If **SKSE Menu Framework** is installed, open its menu and navigate to **SFootRestrictor → Settings** (saved to `Data/SKSE/Plugins/SFootRestrictor.json`) to configure:
  - **General → Enable Hotkey**: enabled by default; unchecking prevents **Left Shift + F6** from toggling the plugin.
  - **Foot Restrictor Mechanism**:
    - **Method 1: Auto minimum pitch from high heels height** (default) — clamps foot local pitch to at least `min(asin(heelHeight / 15.0) + 30°, 90°)`.
    - **Method 2: Fixed pitch angle from manual input** — fixes foot local pitch strictly to a user-specified angle in degrees (default `65.0°`, allowed range `0.0°–90.0°`).
    - **Method 3: Custom minimum pitch angle from manual input** — clamps foot local pitch to at least a user-specified angle in degrees (default `65.0°`, allowed range `0.0°–90.0°`); pitch above that minimum follows the animation.

## Building from Source

### Prerequisites

- Windows x64
- Visual Studio 2022 with the "Desktop development with C++" workload
- CMake >= 3.21
- Git
- vcpkg with the `VCPKG_ROOT` environment variable set

### Getting the Source (with submodules)

`extern/CommonLibVR` is managed as a git submodule (CommonLibSSE-NG, `ng` branch). Clone recursively to fetch it:

```powershell
git clone --recurse-submodules https://github.com/Gaoyadian-arch/SFootRestrictor.git
cd SFootRestrictor

# If the repository was already cloned without submodules:
git submodule update --init --recursive
```

### Configure and Build (Release / MSVC)

```powershell
$env:VCPKG_ROOT = 'C:\vcpkg'  # replace with your vcpkg path
cmake --preset build-release-msvc
cmake --build --preset release-msvc
```

- The first configure installs the dependencies declared in `vcpkg.json` through vcpkg; it needs network access and may take several minutes.
- Build outputs go to `build/release-msvc/`; the post-build step copies the DLL and PDB to `data/SKSE/Plugins/`.
- `build/`, build logs, PDBs, and similar artifacts are ignored by `.gitignore`.

## Architecture and Event Flow

```text
SexLab AnimationStart / AnimationEnd (Form.SendModEvent on thread quest)
        |
        v  SKSE::ModCallbackEvent
SceneEventListener (C++)
  - validates sender (sslThreadController / sslThreadModel)
  - reads actors via GetPositions() (P+) or ::Positions_var (1.6x)
        |
        v
ActorCheckUtils + BoneTransformManager / BoneCache
        |
        v
Hook: apply active pitch restriction (Method 1 auto min / Method 2 fixed / Method 3 custom min; toe rotations restored in full)
```

On `kInputLoaded`, the plugin loads persisted settings from `Data/SKSE/Plugins/SFootRestrictor.json` and registers the input sink. When `kDataLoaded` is received and `SexLab.esm` is active, it initializes SKEE, installs its vtable hooks, registers the scene event, equipment event, and cell/menu listeners, and registers the optional SKSE Menu Framework settings page if `SKSEMenuFramework.dll` is loaded. Captured foot-bone transforms are stored per actor FormID; the corresponding data is removed when a scene ends or the cache is cleared.

## Known Limitations

- "High heels" is detected by checking for armor in the Feet biped slot. The heel height is read from RaceMenu/SKEE's `NiTransform` override (`"NPC"` / `"internal"`); without RaceMenu/SKEE or height data, the height is treated as 0.
- There is no SkyUI MCM; in-game settings require the optional SKSE Menu Framework, and the default toggle key chord (`Left Shift + F6`) is hardcoded in `src/Main.cpp`.
- The vtable offsets (`0x7D`, `0xAD`, `0x2C`) depend on the current CommonLibSSE-NG and runtime definitions; re-check them before upgrading CommonLib or changing the game runtime.

## Changelog

See [CHANGELOG.md](CHANGELOG.md) or the [Nexus Mods changelog](https://www.nexusmods.com/skyrimspecialedition/mods/204655?tab=logs).

## License and Credits

- Original **OFootBlock** author: Shyuecc.
- SexLab Framework / SexLab P+ and its thread event/API interface.
- CommonLibSSE-NG (`extern/CommonLibVR`).
- OStimAnchorAlign (BluishCat) — reference for pure-C++ SexLab event hooking.
- SKSE Menu Framework (`src/UI/SKSEMenuFramework.h`, MIT license; see `THIRD_PARTY_NOTICES.txt`).
- The SKSE plugin source code and compiled DLL (SFootRestrictor) are licensed under GPL-3.0-or-later. See LICENSE.
