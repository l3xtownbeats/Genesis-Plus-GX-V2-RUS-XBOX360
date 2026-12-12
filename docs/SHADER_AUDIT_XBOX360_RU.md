# Xbox 360 — аудит и отбор качества шейдеров Genesis Plus GX

## Итог отбора

За основу выбран native Xenos filter family из SMAS-Xbox-360, а не случайный набор PC GLSL/Slang-пресетов. Перенесены пять специализированных вариантов: Sharp Bilinear, Bilinear, CRT, CRT Aperture Grille и LCD Grid. Нейтральный passthrough оставлен для reference/bypass.

Главная причина выбора — shader source SMAS специально разделяет эффекты на compile-time варианты. Авторский комментарий в `game.glsl` отмечает, что единый универсальный shader с runtime branches перегружал register pressure и ограничивал Xbox 360 примерно 30 FPS даже при Nearest. Поэтому каждый фильтр остаётся отдельным файлом с заранее выбранным FILTER/CURVE define.

## Выбранные профили

1. **Sharp Bilinear** — основной кандидат для повседневной игры при масштабировании нецелым коэффициентом: лучше сохраняет пиксельную структуру, чем обычный bilinear.
2. **CRT Aperture Grille** — наиболее выразительный CRT-режим: beam reconstruction/scanline weighting плюс RGB aperture grille. Предпочтительный «красивый CRT».
3. **CRT** — более спокойный CRT без RGB aperture grille; меньше визуальной нагрузки и проще читаемость.
4. **LCD Grid** — для ощущения портативного LCD-дисплея.
5. **Bilinear** — простой мягкий режим.
6. **Pixel Perfect / Point** — renderer-native reference и безопасный default; отдельный shader pass для него не требуется.

## Что исключено из активной сборки

Упрощённые самодельные CRT/scanline варианты, ранние экспериментальные Xenos GLSL-порты и PC Slang shader presets не включены в активный shader build. CRT Royale особенно не переносится «как есть»: у него несколько проходов, маски, LUT и требования к памяти/регистрам. HQx/xBRZ также не подменяются упрощёнными CRT-проходами.

## Проверка совместимости

Исходники SMAS рассчитаны на Xenos и xost compiler, но их Vulkan4Xenon runtime нельзя переносить в xSDK frontend механически. В Genesis используется xSDK `xsdk_add_shaders()` и собственный `GxVideoOutput`. Поэтому перенесены только алгоритмы и GLSL-исходники, адаптированные под текущий формат текстуры; shader containers генерируются целевым xSDK build.

## Текущий статус

- Пять выбранных фильтров включены в активный `xsdk_add_shaders()` list.
- `GxVideoOutput` загружает vertex/pixel containers через проверенные xSDK API и выполняет выбранный однопроходный shader draw в eDRAM до отрисовки ImGui overlays.
- В меню настроек добавлен выбор Pixel Perfect, Sharp Bilinear, Bilinear, CRT, CRT Aperture и LCD Grid.
- Pixel Perfect остаётся безопасным default и использует исходный Point/Nearest path.
- Нативная компиляция текущего XEX и shader containers ещё должна завершиться успешно; затем требуются pixel comparison, FPS/frame-time и hardware validation на Xbox 360.
- Two-slot multi-pass chain, LUT, HQx и xBRZ пока не реализованы и не рекламируются как доступные эффекты.

## Release gate

1. Успешная генерация всех выбранных Xenos containers xSDK toolchain.
2. Проверка sampler binding и push-constant layout для каждого фильтра.
3. Подключение одного shader pass и сравнение passthrough с исходным кадром.
4. Аппаратное измерение frame-time и input latency на Xbox 360.
5. Проверка 60 FPS в тяжёлых сценах, долгой сессии, смены ROM и открытия меню.
