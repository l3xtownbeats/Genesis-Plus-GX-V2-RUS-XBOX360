# Отобранные шейдеры Genesis Plus GX — Xbox 360 Xenos

## Источник и метод отбора

Проведена проверка native Xenos shader stack из репозитория [SMAS-Xbox-360](https://github.com/l3xtownbeats/SMAS-Xbox-360), в частности `src/platform/xenon/shaders/game.glsl`, его специализированных вариантов `game_f*_c*_k*.frag` и `video_xenon.cpp`.

Это важнее, чем переносить весь каталог PC Slang: SMAS имеет отдельные compile-time варианты под Xenos. В комментарии исходника прямо зафиксировано, что единый универсальный шейдер с runtime-ветвлением оставлял слишком много регистров и давал около 30 FPS даже на Nearest; поэтому фильтры компилируются раздельными вариантами, чтобы Xenos использовал только нужные инструкции.

В Genesis-порт перенесены алгоритмы, но не чужой Vulkan renderer. Исходники адаптированы под xSDK GLSL → SPIR-V → xost → Xenos container pipeline. RGB выборка приведена к формату входной текстуры xSDK (`XSDK_FORMAT_A8R8G8B8`, Vulkan RGBA channels). Цветовая LUT из SMAS отключена: она связана с их собственной CPU LUT-генерацией и пока не подключена в Genesis.

## Активный shader build allowlist

| Shader | Качество/эффект | Решение |
|---|---|---|
| `smas_sharp_bilinear_xenos.frag` | Sharp Bilinear — чёткие границы пикселей с более мягким переходом при нецелом масштабе | **Выбран** |
| `smas_bilinear_xenos.frag` | Bilinear — мягкое масштабирование без CRT-эффектов | **Выбран** |
| `smas_crt_xenos.frag` | CRT — beam/scanline reconstruction, регулируемая кривизна экрана | **Выбран** |
| `smas_crt_aperture_xenos.frag` | CRT Aperture Grille — CRT плюс RGB aperture mask | **Выбран как наиболее эффектный CRT** |
| `smas_lcd_grid_xenos.frag` | LCD Grid — пиксельная сетка LCD/handheld | **Выбран** |
| `video_passthrough.frag` | Нейтральный bypass/reference | **Выбран для проверки идентичности** |

Все пять фильтров SMAS перенесены как отдельные self-contained GLSL файлы, без include-зависимостей. Они перечислены в `xsdk_add_shaders()` и должны проходить штатную компиляцию xSDK в Xenos containers.

## Что намеренно не загружаем/не собираем

- Старые упрощённые `video_scanlines.frag`, `video_crt.frag`.
- Первые экспериментальные `crt_lottes_xenos.frag`, `crt_aperture_xenos.frag`, `lcd_handheld_xenos.frag`, `sharp_bilinear_xenos.frag`: они не входят в активный CMake shader list.
- PC Slang пресеты CRT Royale, CRT Geom, CRT Pi, CRT Easymode и прочие PC shader chains как есть: они рассчитаны на другой runtime, могут требовать несколько проходов/LUT/масок и не являются готовыми Xenos containers.
- HQx/xBRZ/ScaleFX и тяжёлые много-проходные фильтры: не заявляются как перенесённые, поскольку отдельной Xenos-реализации и измерений пока нет.

## Статус

**Shader assets и Xenos build integration:** добавлены в активный `xsdk_add_shaders()` list.

**Runtime integration:** реализована в `GxVideoOutput`: при инициализации загружаются общий vertex shader и пять отдельных Xenos pixel-shader containers; профиль выбирается в разделе настроек; fullscreen quad рисуется в текущий eDRAM target до ImGui overlays. Pixel Perfect оставляет исходный путь Point/Nearest без shader pass.

**Проверка:** компиляция нативного XEX и всех shader containers для текущего изменения выполняется через GitHub Actions. До успешного завершения сборки и аппаратной проверки на Xbox 360 эти эффекты считаются интегрированными в исходники, но ещё не подтверждёнными на консоли. По умолчанию остаётся Pixel Perfect / Point.

## Ссылки

- SMAS native Xenos shader source: `SuperMarioAllStars-main/src/platform/xenon/shaders/game.glsl`
- SMAS shader variants: `SuperMarioAllStars-main/src/platform/xenon/shaders/game/`
- SMAS runtime mapping and performance notes: `SuperMarioAllStars-main/src/platform/xenon/video_xenon.cpp`
- xSDK shader compiler: `tools/build_shaders.py`, `include/xsdk/xsc.h`, `xenos-toolchain/docs/xsc.md`
