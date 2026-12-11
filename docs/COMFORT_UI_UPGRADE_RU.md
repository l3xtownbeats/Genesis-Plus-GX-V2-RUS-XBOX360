# Comfort UI upgrade — Genesis Plus GX Xbox 360

## Main screen — two permanent sections

The main screen must show both navigation targets immediately:

- **ИГРЫ** — the complete library read from the existing package ROM folder `game:\\roms` (the shipped archive currently contains three sample ROM files there). The list is visible directly on the home screen; do not make the player open a separate file browser just to see the library.
- **НАСТРОЙКИ** — a first-class home-screen section reachable without launching a ROM. It contains global display, graphics, shader, audio, controller and interface settings.

Recommended layout: top-level tabs or two large focusable panels labelled **ИГРЫ** and **НАСТРОЙКИ**. Default focus is the selected game in the library. A dedicated settings shortcut remains visible at all times. The selected section and selected ROM are remembered.

### Games section

- Scan `game:\\roms` at startup and after “Обновить список”; tolerate directory-name case differences on FATX.
- Display every supported ROM found in the folder, not a hardcoded list and not only the three sample games shipped in this archive.
- Build the supported-extension list from the exact Genesis Plus GX core shipped in this XEX; do not list unrelated files.
- Show one unified list with game title/filename, optional cover, and total count.
- Sort A–Z by default; also Z–A, recently played, and folder/name.
- Support controller-first letter search/filter, recently played and favourites.
- A launches; D-pad navigates; LB/RB changes list page/filter; Y opens sort/filter; X opens per-game actions; B returns to the home sections.
- Remember last selection and recent history. Missing/empty `roms` must show an actionable message and path, not a blank page.
- Per-game actions: launch, favourite, view information, set individual display/shader profile, reset that game's overrides.

### Settings section on the home screen

This is global/default configuration and must be available while no ROM is running.

1. **Экран**
   - Aspect ratio: Original 4:3, 16:9, custom.
   - Viewport scale: fit, integer/pixel-perfect, stretch.
   - Custom width/height and X/Y position; safe area/overscan.
   - Reset to safe defaults.
2. **Графика и фильтры**
   - Nearest/linear filtering and other modes only if this build exposes them.
   - Shader preset browser using bundled Xbox 360-compatible `.cg` / `.cgp` content.
   - Group presets by Pixel Perfect, CRT, NTSC, LCD, sharp/bicubic and performance.
   - Preview/apply/revert; show “heavy” warning for multi-pass presets. Do not expose a preset as compatible until tested on this renderer.
3. **Изображение**
   - Gamma and any colour controls actually exposed by this build.
4. **Звук**
   - Resampler and audio options actually exposed by this build.
5. **Управление**
   - Controller mapping, hotkeys and deadzone only where the port exposes them.
6. **Система**
   - Save settings, restore defaults, rescan ROM directory, reset per-game overrides, return to dashboard.

### Per-game settings

Global settings are defaults. An individual game's X/context menu can create an override for that game. The resolution/aspect/shader settings chosen for one ROM must not unexpectedly change other ROMs. If per-content configuration is not supported by the existing runtime, implement it only after the source/runtime path is available; do not simulate profiles with unsupported config keys.

## In-game quick panel

- L3 + R3 pressed simultaneously opens/closes the compact quick panel immediately, without a 0.8-second hold.
- Detect one toggle per simultaneous press edge, re-arm after release, and consume the chord before Genesis input; do not leak held inputs when the panel closes.
- SELECT remains Genesis Mode and START remains a game control. The panel must pause/resume without unloading the core or ROM.
- Pause emulation/audio cleanly while the panel is open; resume from the same state.
- D-pad/left stick navigates; A applies; B goes back/closes; LB/RB changes categories; Y restores the current category defaults.
- Provide quick access to aspect ratio, viewport size/position, shader preset, filtering, save/load state, rewind/fast-forward and return-to-game.
- Show values on the selected row; live preview only for settings proven to be safely mutable.
- Save per-game or global changes explicitly; provide Cancel/Revert.

## Controller UX

- A = confirm / launch selected ROM.
- B = back / close submenu.
- D-pad or left stick = move selection.
- LB/RB = switch tabs or categories.
- X = context actions for selected game or setting.
- Y = sort/filter or reset the current setting, depending on screen.
- L3 + R3 together = immediate in-game quick panel; SELECT and START remain game controls.
- All button meanings are displayed in a persistent footer/help bar and can be remapped where supported.

## Persistence and safety

- Keep the shipped `retroarch.cfg` as the global defaults source unless source audit proves another path is authoritative.
- Preserve unknown config keys and take a backup before writing.
- Do not rewrite the config on every slider tick. Stage changes, preview them, then Save or Cancel.
- Per-game overrides must be keyed by a stable normalized ROM identity (CRC32 plus system/core when possible), with safe fallback to filename.
- Unknown/corrupt values fall back to current known-good defaults; never prevent ROM launch.
- No unverified keys should be added to `retroarch.cfg` merely because a setting appears in the proposed UI.

## What the selected archive actually contains

The selected release RAR was extracted and audited. It contains:
- `default.xex` and `retroarch.cfg`;
- XUI scenes for main menu, settings, ROM file browser, quick menu, controls and shader browser;
- bundled CG/CGP shader assets;
- an existing `roms` folder with three sample ROMs.

The current XUI main scene already contains separate buttons for ROM Browser, Quick Menu, Controls and Settings. The requested improvement is therefore a home-screen reorganisation: make the complete ROM library visible directly on the start screen and place a clear Settings section alongside it, rather than making ROM browsing and settings separate deep-navigation destinations.

The archive does not include the native RetroArch/Xbox 360 C/C++ source or its build project. Its XUI files are compiled XUIB assets, not the original menu source. The config and assets can be audited and staged safely, but a true new main-screen implementation or in-game L3+R3 overlay requires the matching native source/build project (or the exact source fork/revision used to produce this XEX). Do not claim that this spec or a config edit produces a rebuilt executable.

## SMAS reference

Reuse general controller-first ideas from `l3xtownbeats/SMAS-Xbox-360`:
- visible launcher library rather than a deep file-picker workflow;
- a remembered selected game and controller-operated menus;
- reusable menu row types (action, submenu, toggle, choice, slider, label, separator);
- validated configuration values and explicit persistence;
- consistent A/confirm, B/back and shoulder-button navigation.

Do not copy SMAS-specific SNES game logic, ROM formats, rendering code, achievements or gameplay options.

## Implementation gates

1. Identify the exact ROM extensions accepted by the bundled Genesis Plus GX core and confirm recursive enumeration behavior.
2. Reorganise the current XUI home scene into the visible Games + Settings layout; keep the known-good XEX unchanged until the correct build chain is available.
3. Audit each displayed setting against the existing runtime's actual config keys and backend support.
4. Implement immediate L3+R3 edge detection and input consumption in the host input layer; do not add a 0.8-second hold timer.
5. Build the native XEX from the matching source tree, if supplied/recovered.
6. Test ROM list population, navigation, settings save/reload, per-game isolation, hotkey open/close, shader application, viewport adjustment and game resume on physical RGH/JTAG hardware.
