# Двухслотовая цепочка шейдеров Xenos

## Подтверждённый shader compiler

xSDK использует цепочку GLSL → glslang → SPIR-V → xost → Xenos shader container. Сборка исходников выполняется через `xsdk_add_shaders()` и `tools/build_shaders.py`. В отличие от PC Slang runtime, результатом является нативный контейнер Xenos, загружаемый через `xsdk_shader_load()`.

## Отбор лучших исходников

Проанализирован native Xenos shader family проекта SMAS-Xbox-360: `src/platform/xenon/shaders/game.glsl`, его варианты `game_f*_c*_k*.frag` и их выбор в `video_xenon.cpp`.

В Genesis активный CMake allowlist ограничен пятью самостоятельными shader variants и neutral bypass:

- `smas_sharp_bilinear_xenos.frag` — Sharp Bilinear.
- `smas_bilinear_xenos.frag` — Bilinear.
- `smas_crt_xenos.frag` — CRT с beam/scanline reconstruction и compile-time curvature path.
- `smas_crt_aperture_xenos.frag` — CRT Aperture Grille.
- `smas_lcd_grid_xenos.frag` — LCD Grid.
- `video_passthrough.frag` — нейтральный reference.

Каждый фильтр — отдельный файл с FILTER/CURVE compile-time defines. Это сохраняет главный урок исходника SMAS: один универсальный shader с ветвлением на все эффекты перегружает регистры Xenos и резко ухудшает throughput. Цветовая LUT SMAS выключена, потому что она требует отдельного CPU LUT builder и дополнительного texture binding, которых пока нет в Genesis frontend.

Упрощённые ранние CRT/scanline GLSL-файлы и первоначальные экспериментальные профили остаются вне активного CMake list. PC Slang пресеты (включая CRT Royale) не загружаются напрямую: они рассчитаны на другой shader runtime, могут использовать multi-pass, LUT и внешние маски. Их алгоритмы могут служить исследовательским ориентиром, но не являются готовыми Xenos assets.

## Текущая архитектура frontend

`GxVideoOutput` загружает core frame в кольцо из трёх XSDK textures. При запуске он загружает общий `video_quad.vert` и пять раздельных pixel-shader containers. Если выбран Pixel Perfect, кадр выводится прежним ImGui Image path. Для остальных профилей `draw_game_image()` ставит pass в очередь, а главный цикл после `xsdk_gpu_set_target()` выполняет `render_shader_pass()` до ImGui overlays: устанавливаются shaders/literals, push constants, texture+sampler, vertex stream и triangle strip. Итоговый framebuffer затем проходит обычный `xsdk_gpu_resolve()` и present.

В настройках доступны Sharp Bilinear, Bilinear, CRT, CRT Aperture и LCD Grid. Выбор профиля действует в текущем сеансе; сохранение профиля в конфигурацию и двухслотовая multi-pass chain ещё не реализованы.

## План runtime-прохода

1. Сохранить исходную core texture как входной кадр.
2. Создать fullscreen quad с UV, vertex shader и выбранным pixel shader.
3. Установить texture/sampler, vertex layout и push constants через xSDK API.
4. Выполнить один pass в eDRAM render target и resolve в tiled texture.
5. Если включён второй слот, передать результат первого прохода на вход второго.
6. Вывести финальную texture в экранный viewport.
7. Если оба слота выключены — использовать исходный ImGui Image path без дополнительного GPU draw.

Слот 2 должен получать исходный core frame, если слот 1 выключен. Отключение обоих слотов обязано восстанавливать исходное изображение без изменения цвета.

## Ограничения и release gate

- Нельзя объявлять профиль runtime-ready только потому, что его GLSL вошёл в CMake.
- Нужны успешная компиляция Xenos container, корректные sampler bindings/push constants, GPU textured-pass probe и pixel comparison.
- Render target и output texture должны иметь совместимые размеры и tiled layout; чтение/перезапись ресурсов защищается GPU fences.
- Проверить frame pacing, память и input latency на реальной Xbox 360.
- До hardware validation пользовательское меню не должно показывать эти профили как уже работающие.

Текущий default остаётся Pixel Perfect / Point.