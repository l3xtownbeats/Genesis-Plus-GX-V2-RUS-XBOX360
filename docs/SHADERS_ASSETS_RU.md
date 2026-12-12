# Библиотека шейдеров Genesis Plus GX — Xbox 360 Xenos

## Встроенные профили

В XEX собираются отдельные native Xenos shader containers через `xsdk_add_shaders()`. Каждый эффект — отдельный fragment shader variant, а не один универсальный shader с большим количеством runtime-ветвлений.

| Профиль | Назначение | Статус |
|---|---|---|
| Pixel Perfect | исходные пиксели, обход shader pass | безопасный fallback |
| Sharp Bilinear | чёткое масштабирование | основной рекомендуемый |
| Bilinear | мягкая линейная интерполяция | базовый |
| CRT | кинескопная реконструкция и scanlines | включён |
| CRT Aperture | CRT с RGB aperture grille | включён |
| LCD Grid | структура LCD/handheld | включён |
| CRT Lottes | лёгкая CRT реконструкция, малая выборка | экспериментальный |
| CRT Aperture Lite | одна выборка + RGB маска | экспериментальный |
| LCD Handheld | сетка пикселей и субпиксельный рисунок | экспериментальный |
| Sharp Bilinear Lite | дополнительный sharp/soft вариант | экспериментальный |

Итого: девять shader effects плюс Pixel Perfect bypass. Четыре новых эффекта компилируются в Xenos containers и доступны в Graphics settings, но помечены экспериментальными до измерения FPS/frame pacing на физической Xbox 360.

## Архитектура и ограничения Xenos

- GLSL 4.50 subset → SPIR-V → xost → native Xenos microcode выполняется во время сборки XEX.
- Шейдеры компилируются раздельно, чтобы не держать все ветви эффектов и их регистры в одном pixel shader.
- Видеокадр загружается в тройной буфер Xenos textures; renderer выполняет один выбранный pixel-shader pass до ImGui overlay.
- Pixel Perfect остаётся аварийным bypass, если контейнер не загрузился.
- Shader catalogue/preset validator имеет caller-owned capacity, не фиксированную на пять записей; он проверяет ID, shader path, количество проходов, LUT budget и необходимость промежуточного target.

## Что пока не заявляется

Текущий production renderer — одно-проходный. Shader preset manager валидирует расширяемые описания цепочек, но реальный multi-pass renderer с промежуточными Xenos render targets, resolve/fence lifecycle и цепочками из нескольких эффектов ещё не подключён. Не следует считать CRT Royale, HQx, xBR/xBRZ, ScaleFX или PC Slang-пресеты портированными: им нужны отдельные Xenos реализации, дополнительные проходы/LUT и профилирование.

## Release gate

1. Успешная xSDK/xost сборка всех shader containers.
2. Успешная компиляция и линковка native XEX.
3. Проверка правильности цветов/UV/аспекта и отсутствие tearing.
4. FPS/frame-time сравнение каждого экспериментального эффекта на реальной Xbox 360.
5. Длительная игровая сессия и переключение профилей во время игры.

До завершения hardware checks экспериментальные профили остаются опциональными; Sharp Bilinear — основной профиль, Pixel Perfect — гарантированный fallback.
