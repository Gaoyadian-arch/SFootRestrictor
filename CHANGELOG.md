# Changelog

All notable changes to **SFootRestrictor** are documented in this file.  
Nexus Mods page: <https://www.nexusmods.com/skyrimspecialedition/mods/204655>

## [0.5] - 2026-12-30

### Added
- **Optional SKSE Menu Framework UI** (soft runtime dependency; plugin works normally without SKSE Menu Framework installed):
  - Registers **SFootRestrictor → Settings** with **General** and **Foot Restrictor Mechanism** sections.
  - **Enable Hotkey** toggle (default: enabled) to enable or disable the **Left Shift + F6** hotkey, with in-game console feedback (`Hotkey for SFootRestrictor is now enabled/disabled`).
  - Three selectable foot restrictor mechanisms:
    - **Method 1: Auto minimum pitch from high heels height** *(default)* — clamps foot local pitch to at least the heel-height-derived minimum; pitch above the minimum follows the animation.
    - **Method 2: Fixed pitch angle from manual input** — fixes foot local pitch strictly to a user-specified angle (`0°–90°`, default `65°`).
    - **Method 3: Custom minimum pitch angle from manual input** — clamps foot local pitch to at least a user-specified angle (`0°–90°`, default `65°`); pitch above that minimum follows the animation.
- **Persistent Settings**: saves menu choices to `Data/SKSE/Plugins/SFootRestrictor.json` across game restarts (created only when a setting is modified).

### Changed
- **Updated automatic minimum pitch formula (Method 1)**: changed from `asin(heelHeight / 20.0) + 10°` to `min(asin(clamp(heelHeight / 15.0, 0, 1)) + 30°, 90°)` (effective foot length `15.0`, `30°` base offset, and a `90°` upper cap).
- **Improved hotkey input handling**: iterates the full `RE::InputEvent` linked list, filters for keyboard button events, clears chord state when disabled or when SKSE Menu Framework opens, and logs hotkey toggles to `SFootRestrictor.log`.

## [0.4] - 2026-12-29

### Changed
- **Pure C++ SKSE plugin (removed ESP & Papyrus scripts)**:
  - Replaced `SFootRestrictor.esp` and `SFootRestrictorQuest.psc`/`.pex` with direct C++ SexLab scene hooking via `SKSE::ModCallbackEvent` (`AnimationStart` / `AnimationEnd`) and sender thread-quest validation (`sslThreadController` / `sslThreadModel`).
  - Supports both **SexLab P+** (`GetPositions()` VM dispatch with main-thread task marshaling and per-thread stale-callback guards) and **SexLab 1.6x** (`::Positions_var`).
  - Removed the **ConsoleUtilSSE NG** dependency; the mod is now DLL-only with no plugin slot or save-file footprint.
  - Checks for `SexLab.esm` on `kDataLoaded` and idles cleanly if SexLab is not active.

### Fixed
- **Fixed foot pitch angle decoding**: fixed ~10° ankle snapping/oscillation across the 45° boundary caused by CommonLibSSE-NG's `NiFastATan2` sign bug inside `RE::NiMatrix3::ToEulerAnglesXYZ`, replacing it with an exact `std::asin` / `std::atan2` XYZ Euler decomposition matching `RE::NiMatrix3::SetEulerAnglesXYZ`.
