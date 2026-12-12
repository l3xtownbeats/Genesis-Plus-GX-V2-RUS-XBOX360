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

## Следующий этап: двухслотовая цепочка

1. Создать отдельные промежуточные XSDK textures с совместимым tiled layout.
2. Выполнить Slot 1 в eDRAM target и resolve в промежуточную текстуру.
3. Передать результат Slot 1 как вход Slot 2; если Slot 1 выключен, Slot 2 читает исходный core frame.
4. Resolve финального результата и вывести его в экранный viewport.
5. Синхронизировать чтение/запись текстур GPU fences и исключить read/write aliasing.
6. Добавить независимые intensity controls и сохранение двух выбранных профилей.

## Ограничения и release gate

- Текущий код реализует один shader pass; chained multi-pass пока не реализован.
- Успешная генерация Xenos containers и сборка XEX обязательны для подтверждения build integration.
- Затем нужны pixel comparison passthrough/original, проверка push-constant layout и sampler bindings.
- Render-target resolve, tiled layout и GPU fences должны быть проверены на реальном кадре.
- Измерить frame-time/input latency и проверить 60 FPS в тяжёлых сценах на физической Xbox 360.
- Наличие профиля в меню означает наличие runtime-кода, но не заменяет аппаратную валидацию.

Текущий default остаётся Pixel Perfect / Point.