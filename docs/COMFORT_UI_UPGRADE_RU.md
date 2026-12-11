# Comfort UI upgrade — Genesis Plus GX Xbox 360

## Goal

Turn the existing RetroArch/XUI package into a controller-first console library. Keep the current Genesis Plus GX core, XEX and Xbox 360 rendering/input backend intact until a native buildable source tree is available. Reuse the interaction principles from l3xtownbeats/SMAS-Xbox-360, not its game-specific implementation.

## Main screen: ROM library

- Start in `game:\\Roms` (the package's `Roms` directory).
- Enumerate supported Genesis/Mega Drive ROMs recursively; do not require users to add each game manually.
- Show one unified alphabetized list, with folders, filename, optional cover, and a visible count.
- Sort: A–Z (default), Z–A, recently played, file name, folder.
- Filter/search by controller-friendly letter groups; clear filter with B.
- Remember the last selected game and directory.
- A launches; B goes up one directory; Y opens list/sort options; X opens per-game actions.
- Empty/missing ROM directory must show a helpful message and a path hint, never a blank screen.

## In-game quick panel

- SELECT / Back opens and closes the quick panel without unloading the running core or ROM.
- If SELECT is also needed by the game/core, expose a configurable alternative chord (default proposal: hold Guide/Start for 1 second) and a remappable hotkey in Controls.
- The panel pauses emulation while open and returns to the exact frame/state when closed.
- D-pad/left stick navigates; A applies; B goes back; LB/RB switches categories; Y restores the current category defaults.
- Show current values on the same row; preview changes immediately where the backend supports it.
- Save changes explicitly with «Сохранить для этой игры» or «Сохранить глобально»; offer «Отменить изменения».

### Categories and order

1. **Экран** — aspect ratio (4:3/16:9/custom), integer/fit/stretch scaling, horizontal/vertical position and size, safe area/overscan, reset viewport.
2. **Фильтры** — nearest, bilinear, sharp/bicubic, HQx/xBR where supported; CRT light/medium/heavy; scanlines, curvature, mask; compatible Xbox 360 CG/CGP shader browser only.
3. **Изображение** — brightness, contrast, saturation, gamma, color temperature.
4. **Звук** — volume, mute, audio latency and resampler if exposed by this build.
5. **Управление** — button mapping, hotkey assignment, deadzone, controller port; hotkey enable/disable.
6. **Игра** — region/BIOS only if supported, rewind, fast-forward, save/load state, SRAM and per-game options.
7. **Система** — save configuration, reset category, reset all, return to library, quit to dashboard.

## Persistence model

- Global defaults in `retroarch.cfg`.
- Per-game overrides keyed by normalized ROM basename/CRC when supported by this RetroArch build.
- Do not rewrite global config on every slider movement. Stage changes in memory and commit on explicit save.
- Back up the previous config before migration; preserve unknown keys.

## Xbox 360 constraints

- Keep the current XEX ABI and core loading path unchanged.
- Do not assume desktop OpenGL/Vulkan shader support. The current package contains legacy CG/CGP assets; only expose presets confirmed to load on the Xbox 360 renderer.
- Expensive CRT Royale/multi-pass presets must not be defaults. Prefer low-cost presets and keep a no-shader fallback.
- Keep 720p/1080p output settings separate from the emulated game's aspect ratio. A 1080p display mode does not guarantee every shader can render at 1080p.
- Test on physical RGH/JTAG hardware. Xenia smoke tests do not certify input timing, shader speed, or menu focus.

## Porting reference

The SMAS project provides useful controller-first patterns: a menu model with Action/Submenu/Toggle/Choice/Slider/Label/Separator rows; SELECT/Back as menu action; D-pad navigation; A confirm; B back; validated settings and INI persistence; remembered launcher selection and a useful empty-library state.

Do not copy SMAS game logic, rendering code, or SNES-specific options into Genesis Plus GX. Adapt only generic menu interaction and configuration ideas to existing RetroArch/XUI interfaces.

## Implementation gates

1. Confirm actual Xbox 360 input button numbering and whether SELECT is already consumed by the active game/core.
2. Confirm the XUI file-browser supports recursive scanning and the ROM extensions used by this Genesis Plus GX build.
3. Confirm the runtime reads `default_rom_startup_dir` from this exact config path.
4. Implement and validate the menu hotkey in the existing Xbox 360 input layer before claiming in-game overlay support.
5. Test ROM enumeration, hotkey open/close, shader switching, viewport adjustment, config save/reload and game resume on physical console.