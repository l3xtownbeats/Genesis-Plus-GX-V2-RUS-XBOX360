# Двухслотовая цепочка шейдеров Xenos

## Подтверждённые API

В xSDK доступны:
- `xsdk_shader_load()` — загрузка Xenos shader container;
- `xsdk_shader_link()` — связывание vertex/pixel shader;
- `xsdk_gpu_set_shaders()` — установка пары;
- `xsdk_gpu_set_texture()` — texture/sampler fetch;
- `xsdk_gpu_set_target()` и `xsdk_gpu_resolve_texture()` — проход через eDRAM с resolve в texture;
- `xsdk_xsc_compile()` — компиляция SPIR-V в Xenos container.

Текущий `GxVideoOutput` пока не использует эти API: он загружает кадр в кольцо из трёх текстур и показывает его через ImGui Image. Добавлены исходники `video_quad.vert`, `video_passthrough.frag`, `video_scanlines.frag` и `video_crt.frag` в `src/graphics/shaders/`; CMake запускает `xsdk_add_shaders()` для их компиляции в Xenos containers. Они пока не загружаются и не выполняются runtime-рендерером.

## Контракт пользовательских слотов

Порядок неизменен:

`Core frame → Shader 1 → Shader 2 → Display`

- Каждый слот имеет собственный enable и собственный effect ID.
- Выключенный слот пропускается без дополнительного GPU draw.
- Если включён только Shader 2, он получает исходный core frame.
- Если включены оба, Shader 2 получает результат Shader 1.
- Отключение обоих возвращает исходный renderer-native вывод.
- Point/Linear остаётся отдельной настройкой sampler, а не эффектом шейдера.
- Состояние двух слотов хранится независимо от настроек фильтрации и темы меню.

## План GPU-прохода

1. Core frame остаётся входной текстурой, принадлежащей текущему слоту видеокольца.
2. Для активного Shader 1 создаётся fullscreen quad, устанавливаются его Xenos vertex/pixel containers и sampler, выполняется draw в eDRAM target, затем resolve в промежуточную texture.
3. Для активного Shader 2 повторяется тот же путь, но источником становится результат предыдущего активного прохода.
4. Финальная texture передаётся в UI как изображение в рассчитанном viewport.
5. Если оба слота выключены, сохраняется нынешний прямой путь без resolve/draw overhead.

Render target и выходные texture должны иметь согласованные размеры и tiled layout. Текстуры нельзя перезаписывать, пока fence предыдущего кадра не завершён. Shader containers и их таблицы должны жить не меньше загруженных `XsdkShader`; освобождение выполняется только после завершения GPU fence.

## Ограничения реализации

- PC GLSL/Cg файл не является Xenos shader container и не загружается напрямую.
- Shader container должен быть собран совместимым xost/XSC toolchain и проверен через `xsdk_shader_load()`.
- Сначала собираются контейнеры из tracked GLSL-исходников: neutral passthrough, Scanlines и CRT.
- Затем реализуется и проверяется один нейтральный textured pass с pixel-exact bypass.
- После GPU-проверки подключаются Scanlines и CRT как опциональные профили; неподтверждённые эффекты остаются скрыты.
- Не включать эффект в UI до проверки контейнера, sampler, vertex layout, constants, render-target resolve и fence lifetime.
- Два прохода включаются только при измеренном бюджете frame time; текущий Point/Nearest baseline всегда остаётся доступен.

## Release gate

1. Host-тесты модели двух слотов: bypass, slot 1 only, slot 2 only, оба слота, сохранение комбинации.
2. XEX compile с `-Werror`.
3. GPU probe: один textured pass, затем два chained pass.
4. Сравнение bypass с прежним renderer-native изображением.
5. Проверка 720p frame pacing, fence reuse и памяти на реальной Xbox 360.
6. Длительная сессия со сменой ROM и открытием/закрытием меню.

До прохождения этих проверок интерфейс не показывает фиктивные эффекты и не объявляет двухслотовую цепочку готовой.
