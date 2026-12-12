# GPU-шейдеры Genesis Plus GX для Xbox 360

## Что добавлено

Исходники рассчитаны на закреплённый xSDK/Xenos toolchain и компилируются в нативные Xenos shader containers на этапе сборки XEX:

| Исходник | Назначение | Стоимость |
|---|---|---|
| `video_quad.vert` | Fullscreen quad, UV | Общий vertex stage |
| `video_passthrough.frag` | Нейтральный проход без изменения пикселей | 1 texture fetch |
| `video_scanlines.frag` | Регулируемые scanlines | 1 texture fetch + простая математика |
| `video_crt.frag` | CRT: лёгкая кривизна, RGB separation, scanlines, aperture grille, vignette | 3 texture fetch + математика |

Сборка использует штатный `xsdk_add_shaders()` и `tools/build_shaders.py` из закреплённого xSDK. PC GLSL не передаётся непосредственно GPU: xSDK переводит GLSL → SPIR-V → Xenos shader container.

## Параметры

Оба эффекта принимают push constants:

- `source_size`: ширина и высота исходного кадра;
- `scanline_strength`: 0.0–1.0;
- `mask_strength`: 0.0–1.0 (CRT).

Рекомендуемые начальные значения: Scanlines 0.20; CRT scanlines 0.18 и mask 0.12. Для CRT предпочтителен Point sampling исходного кадра; Linear можно включить отдельно после проверки на реальном Xenos.

## Важное ограничение текущей интеграции

Эта поставка добавляет и компилирует shader assets, но не включает эффекты в меню и не переключает рендерер на shader pass. Текущий `GxVideoOutput` по-прежнему выводит core texture через ImGui. Это сделано намеренно: GPU target/resolve, vertex layout, constants и fence lifetime должны быть интегрированы и проверены отдельно, прежде чем активировать цепочку. Не объявлять CRT/Scanlines работающими в игре до этого этапа.

## Порядок включения

1. Сборка XEX должна успешно сгенерировать `genesis_plus_gx_xbox360_shaders.h`.
2. Загрузить vertex/pixel containers через `xsdk_shader_load()`, применить vertex layout.
3. Провести один нейтральный проход и сравнить с bypass.
4. Подключить Scanlines и CRT как опциональные профили.
5. Проверить frame pacing, render-target resolve, texture reuse и GPU fences на Xbox 360.

До аппаратной проверки Pixel Perfect/Point остаётся безопасным профилем по умолчанию.
