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
| `smas_crt_xenos.frag` | CRT — beam/scanline reconstruction с низкой нагрузкой на Xenos | **Выбран** |
| `smas_crt_aperture_xenos.frag` | CRT Aperture Grille — CRT плюс RGB aperture mask | **Выбран как наиболее эффектный CRT** |
| `smas_lcd_grid_xenos.frag` | LCD Grid — пиксельная сетка LCD/handheld | **Выбран** |
| `video_passthrough.frag` | Нейтральный bypass/reference | **Выбран для проверки идентичности** |

Все пять фильтров SMAS перенесены как отдельные self-contained GLSL файлы, без include-зависимостей. Они перечислены в `xsdk_add_shaders()` и должны проходить штатную компиляцию xSDK в Xenos containers.

## Что намеренно не загружаем/не собираем

- Старые упрощённые `video_scanlines.frag`, `video_crt.frag`.
- Первые экспериментальные `crt_lottes_xenos.frag`, `crt_aperture_xenos.frag`, `lcd_handheld_xenos.frag`, `sharp_bilinear_xenos.frag`: они не входят в активный CMake shader list.
- PC Slang пресеты CRT Royale, CRT Geom, CRT Pi, CRT Easymode и прочие PC shader chains как есть: они рассчитаны на другой runtime, могут требовать несколько проходов/LUT/масок и не являются готовыми Xenos containers.
- HQx/xBRZ/ScaleFX и тяжёлые много-проходные фильтры: не заявляются как перенесённые, поскольку отдельной Xenos-реализации и измерений пока нет.

## Вывод по внешним shader-проектам и целевому качеству

Проверены также upstream-направления libretro GLSL/Common Shaders: Sharp Bilinear, xBR/xBRZ, Super-xBR, HQx, CRT Guest Advanced и CRT Royale.

- **Основной режим для Genesis/Mega Drive: Sharp Bilinear.** Это наиболее разумный компромисс для Xenos: сохраняет геометрию пиксель-арта и уменьшает резкость ступенчатого масштабирования на нецелом коэффициенте. В качестве upstream-ориентира использован public-domain Sharp Bilinear от Themaister; текущая реализация в проекте — отдельный Xenos-порт SMAS.
- **CRT Aperture / CRT:** оставлены дополнительными художественными режимами, а не включены по умолчанию. Они имитируют дисплей и намеренно добавляют маску/скан-линии; это не способ получить более резкую исходную графику.
- **xBRZ / Super-xBR:** не включены в текущий XEX allowlist. В upstream-пресетах xBRZ обычно требует дополнительного прохода/масштабирования, а Super-xBR — нескольких проходов. Их нельзя безопасно просто скопировать в одно-проходный Xenos renderer; нужна отдельная реализация, проверка регистра/инструкций и FPS.
- **HQx:** не включён, поскольку upstream-реализация требует lookup texture (LUT) и отдельной поддержки её загрузки/биндинга. Без LUT это не тот же алгоритм HQx.
- **CRT Guest Advanced / CRT Royale:** самые насыщенные по имитации ЭЛТ, но рассчитаны на более мощные GPU и/или цепочки проходов, LUT/маски и дополнительные возможности shader runtime. Перенос полного пресета на Xbox 360 без переработки был бы неверным выбором по производительности и совместимости.

### Разрешение 1080p и 4K

Шейдер повышает качество масштабирования уже имеющегося кадра, но не создаёт новые детали, которых нет в исходном кадре Mega Drive. Xbox 360 не становится 4K-консолью от включения фильтра: конечное разрешение сигнала задаётся видеорежимом XEX и возможностями консоли, а 4K-телевизор может масштабировать полученный сигнал самостоятельно. В текущем `main.cpp` выбран режим 1280×720; переход на 1080p требует отдельной проверки поддерживаемого xSDK display mode, eDRAM budget, framebuffer и реальной консоли. 4K framebuffer для Xenos не планируется.

## Выбор фильтра в меню и сохранение

В разделе **Настройки → Графика** добавлен выбор активного Xenos-профиля. Выбранный профиль сохраняется в `video.shader` и применяется к `GxVideoOutput` сразу после изменения и при загрузке конфигурации. Если нужный контейнер не загрузился в текущем XEX, выбор сбрасывается на Pixel Perfect, чтобы меню не показывало неработающий эффект.

Исследовательская проверка upstream xBR-lv2 (Hyllian / libretro GLSL) показала, что исходный алгоритм использует широкое окно соседних пикселей, множество varyings и около двадцати выборок текстуры на фрагмент. Это не готовый low-cost вариант для текущего одно-проходного Xenos профиля; его нельзя просто добавить в allowlist без отдельного Xenos-порта и аппаратного FPS-профилирования. HQx также требует LUT-прохода. Поэтому текущий список остаётся ограниченным проверенными одно-проходными Xenos-вариантами.

## Статус

**Shader assets и Xenos build integration:** добавлены в активный `xsdk_add_shaders()` list.

**Runtime integration:** реализована в `GxVideoOutput`: при инициализации загружаются общий vertex shader и пять отдельных Xenos pixel-shader containers; профиль выбирается в разделе настроек; fullscreen quad рисуется в текущий eDRAM target до ImGui overlays. Pixel Perfect оставляет исходный путь Point/Nearest без shader pass.

**Проверка:** компиляция нативного XEX и всех shader containers для текущего изменения выполняется через GitHub Actions. До успешного завершения сборки и аппаратной проверки на Xbox 360 эти эффекты считаются интегрированными в исходники, но ещё не подтверждёнными на консоли. По умолчанию выбран Sharp Bilinear; если shader container не загрузится, renderer автоматически остаётся на исходном Pixel Perfect / Point пути.

## Ссылки

- SMAS native Xenos shader source: `SuperMarioAllStars-main/src/platform/xenon/shaders/game.glsl`
- SMAS shader variants: `SuperMarioAllStars-main/src/platform/xenon/shaders/game/`
- SMAS runtime mapping and performance notes: `SuperMarioAllStars-main/src/platform/xenon/video_xenon.cpp`
- xSDK shader compiler: `tools/build_shaders.py`, `include/xsdk/xsc.h`, `xenos-toolchain/docs/xsc.md`
