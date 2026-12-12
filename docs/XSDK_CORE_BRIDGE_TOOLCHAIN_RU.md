# Genesis Plus GX ↔ xSDK: матрица toolchain и план интеграции

**Дата аудита:** 11 декабря 2026 года  
**Статус:** ИССЛЕДОВАНО; target core/XEX ещё не собран.  
**Назначение:** зафиксировать, какие Xbox 360 targets существуют в закреплённом Genesis Plus GX, какой ABI использует текущий xSDK и почему нельзя смешивать готовые объектные библиотеки.

## 1. Зафиксированные upstream-ревизии

| Компонент | Ревизия | Что подтверждено |
|---|---|---|
| Genesis Plus GX | `2499cd3e3d1d8b7d0130d8b2825adb4cc608b2c0` | `Makefile.libretro` содержит Xenon/libxenon и XEDK/MSVC 2010 targets |
| xSDK | `9e6de98f6b5d737bce0fecd2864edae94bdd2637` | GCC 15.3.0 / binutils 2.47 / newlib 4.6.0; target `powerpc-xsdk-elf` |
| XSDK CMake toolchain | тот же xSDK commit | `cmake/xsdk.cmake`, `xsdk_add_xex()`, static link через `build/libxsdk.a` |

Источники:
- https://github.com/ekeeke/Genesis-Plus-GX/tree/2499cd3e3d1d8b7d0130d8b2825adb4cc608b2c0
- https://github.com/ekeeke/Genesis-Plus-GX/blob/2499cd3e3d1d8b7d0130d8b2825adb4cc608b2c0/Makefile.libretro
- https://github.com/xenosworks/xsdk/tree/9e6de98f6b5d737bce0fecd2864edae94bdd2637
- https://github.com/xenosworks/xsdk/blob/9e6de98f6b5d737bce0fecd2864edae94bdd2637/docs/GETTING_STARTED.md
- https://github.com/xenosworks/xsdk/blob/9e6de98f6b5d737bce0fecd2864edae94bdd2637/cmake/xsdk.cmake

## 2. Какие Xbox 360 targets реально имеются в Genesis Plus GX

В закреплённом `Makefile.libretro` обнаружены две независимые ветки:

### 2.1 `platform=xenon`

- Компилятор: `xenon-gcc`.
- Архиватор: `xenon-ar`.
- Выход: `genesis_plus_gx_libretro_xenon360.a`.
- Определения: `__LIBXENON__`, `ALT_RENDER`, big-endian.
- Режим: статическая библиотека.

Это target экосистемы Xenon/libxenon. Он не производит XEX и не становится совместимым с xSDK лишь потому, что обе цели рассчитаны на Xbox 360.

### 2.2 `platform=xbox360_msvc2010`

- Компилятор: `$(XEDK)/bin/win32/cl.exe`.
- Архиватор/линкер библиотеки: `$(XEDK)/bin/win32/lib.exe`.
- Include: `$(XEDK)/include/xbox`.
- Lib: `$(XEDK)/lib/xbox`.
- Определения: `_XBOX`, `_XBOX360`.
- Выход: `genesis_plus_gx_libretro_xdk360.lib`.
- Режим: статическая библиотека, не XEX.

Наличие этой цели — важное подтверждение исторического Xbox 360 MSVC/XEDK-пути. Но это не библиотека для автоматической линковки с современным xSDK.

## 3. ABI нынешнего xSDK

В xSDK на зафиксированной ревизии заявлен собственный toolchain:

- GCC 15.3.0;
- binutils 2.47;
- newlib 4.6.0;
- target triple `powerpc-xsdk-elf`;
- специальная calling convention `-mcall-xsdk`;
- ELF marker `EF_PPC_XSDK`, который позволяет линкеру отклонять объекты с другой calling convention;
- статическая линковка через `build/libxsdk.a`;
- CMake toolchain `cmake/xsdk.cmake`;
- упаковка ELF в XEX через `tools/elf2xex.py` / `xsdk_add_xex()`.

Следовательно:

1. XEDK/MSVC 2010 `.lib` нельзя считать совместимой с xSDK GCC 15.3.
2. Xenon/libxenon `.a` нельзя считать совместимой с xSDK GCC 15.3.
3. Нельзя смешивать их object-файлы, CRT, заголовки и системные библиотеки без специального доказанного ABI bridge.
4. Production core необходимо компилировать тем же xSDK compiler/toolchain, которым собран host, либо отдельно доказать совместимость всех ABI/runtime границ.

**Рабочее направление:** подготовить отдельный Genesis Plus GX build target / CMake subproject под `powerpc-xsdk-elf`, а не линковать заранее собранные `.a` / `.lib` от другой среды.

## 4. XSDK input API: проверка текущего адаптера

В xSDK `include/xsdk/kernel.h` подтверждены:

- `INPUT_STATE` с полем `gamepad`;
- кнопки `INPUT_GAMEPAD_*`;
- триггеры и оси `thumb_lx/ly/rx/ry`;
- `ERROR_SUCCESS = 0`;
- `XamInputGetState(uint32_t user_index, uint32_t flags, INPUT_STATE *state)`.

Текущий `src/platform/xsdk_input.c` использует этот контракт: один poll слота 0 и слота 1 на кадр, отдельная карта в libretro ports 0/1, а L3+R3 вычисляется из того же P1 snapshot. Геттеры читают кэш и не вызывают второй XAM poll.

В host CI добавлен test-only shim с теми же полями/константами, чтобы компилировать **реальный** `xsdk_input.c` и проверять:
- ровно один XAM poll каждого слота на кадр;
- независимые P1/P2 состояния;
- оси, кнопки и trigger threshold;
- немедленный L3+R3 edge-trigger;
- блокирование утечки L3/R3 до полного отпускания;
- disconnect без очистки второго порта.

Этот host test подтверждает переносимую логику и соответствие ожидаемому API shape, но не заменяет target compile и проверку на физической Xbox 360.

## 5. Следующий инженерный gate

1. Получить/подготовить воспроизводимую среду xSDK по Getting Started: Linux/WSL, toolchain build, затем `make` самого xSDK.
2. Создать минимальный XEX на xSDK CMake toolchain и подтвердить link/packaging.
3. Подключить закреплённый Genesis Plus GX как исходный C source tree к отдельной CMake target.
4. В первую очередь собрать минимальный статический core под `powerpc-xsdk-elf`, без MSVC/libxenon prebuilt objects.
5. Разобрать compile errors: endian/config defines, libc/POSIX assumptions, aligned memory, math and file API.
6. Пройти link и проверить unresolved symbols/runtime; только после этого поднимать полный XEX host.
7. Добавлять в production host уже проверенные input/config/catalog modules.
8. Сохранить manifest, map/size reports и CI artifact для каждого экспериментального XEX.

## 6. Экспериментальная сборка core в GitHub Actions

Добавлены воспроизводимые файлы проекта:

- `tools/build_genesis_core_xsdk.sh` — проверяет точные upstream SHA, подготавливает xSDK toolchain, собирает SDK и затем компилирует Genesis Plus GX под `powerpc-xsdk-elf`.
- `.github/workflows/xsdk-genesis-core-build.yml` — запускает сборку в Ubuntu runner, кэширует установленный toolchain и загружает архив/отчёты как Actions artifact.
- Выходной файл: `out/xsdk-genesis-core/genesis_plus_gx_xsdk.a`.

Для первого bring-up CHD временно отключён (`HAVE_CHD=0`); используется big-endian, 16-bit RGB565, `ALT_RENDERER` + `ALIGN_LONG` и compiler flags `-mcpu=cell -fno-pic`, согласованные с xSDK CMake toolchain. Источник core остаётся закреплённым на указанном commit. Значения и определения задаются явно в скрипте, без подмены upstream исходников.

Важно: selector `platform=xenon` используется только для выбора upstream списка исходников и правила создания статического архива. Компилятор и архиватор подменяются на xSDK GCC/ar. Ни `__LIBXENON__`, ни объектные файлы Xenon/libxenon не используются. Это экспериментальная адаптация build recipe, которую нужно оценивать по фактическому логу target build.

### 6.1 GCC 15.3 host utility compatibility

Workflow #4 дошёл до сборки pinned xSDK host tools и остановился на `-Werror=maybe-uninitialized` в `src/xsc_unroll.c`: GCC не доказал инициализацию `va/vb` в constant-folding функции `interpret_float()`. Код использует эти значения только после того, как `find_float()` вернул true.

В `tools/build_genesis_core_xsdk.sh` добавлен точечный идемпотентный patch:
- проверяется точный pinned Git commit до изменения;
- проверяется точный контекст исходника; при несовпадении скрипт останавливается;
- `double va, vb` заменяется на `double va = 0.0, vb = 0.0`;
- `-Werror` остаётся включённым;
- SHA-256 изменённого host utility записывается в build manifest.

Это build-only исправление host-side shader compiler utility, а не патч Genesis Plus GX runtime и не обход ABI-проверок.

**Результат workflow #5 — SUCCESS (11 декабря 2026):**
- Genesis Plus GX успешно скомпилирован pinned xSDK GCC 15.3.0 / `powerpc-xsdk-elf`.
- Статический core archive: `genesis_plus_gx_xsdk.a`, **4,562,816 bytes**.
- SHA-256 core archive: `24eb1974292e5fc72a33d94cb15c92a07052a6b201654678574af9b554e10f08`.
- В архиве **71 object member**.
- В `defined_symbols.txt` присутствуют основные libretro exports: `retro_api_version`, `retro_init`, `retro_load_game`, `retro_run`, `retro_set_environment`, video/audio/input callbacks, state serialization и memory access.
- Actions artifact: `genesis-plus-gx-xsdk-core`, artifact ID `16555978613`, ZIP size **1,353,014 bytes**.
- SHA-256 загруженного ZIP: `397ceb384a38dc2c2c3e321fb347038c87102c8a497e542d0c16a6352ab00562`.
- Artifact содержит core archive, `build_manifest.txt`, `SHA256SUMS`, object member list, symbols и build logs. Внутренние SHA-256 сверены локально с файлами архива.

Ссылки:
- Workflow run #5: https://github.com/l3xtownbeats/Genesis-Plus-GX-V2-RUS-for-Xbox-360-FREEBOOT-RGH-/actions/runs/48844924568
- Artifact скачивается из раздела Artifacts этого run.

**Граница результата:** это настоящая статическая библиотека Genesis Plus GX, но не linked XEX. Линковка core + host, XEX packaging, Xenos video/audio integration и запуск на физической Xbox 360 ещё не пройдены.

### 6.2 Следующая target-проверка — frontend xSDK compile smoke

В `tools/build_genesis_core_xsdk.sh` добавлен следующий gate: тем же pinned target compiler, реальными xSDK headers и строгими `-Wall -Wextra -Wpedantic -Werror` отдельно компилируются все 17 portable frontend C-модулей. Это проверяет реальную совместимость input, storage, settings, launcher, menu model и libretro host с target compiler; compile-only smoke archive **не является линковкой XEX**. Для этого изменения запускается workflow #6.


## 7. Ограничения текущего статуса

- Новый Genesis Plus GX core для xSDK пока не собран.
- Интегрированный frontend/renderer/audio/video callback runtime пока не подтверждён.
- Успешные host tests не доказывают запуск нового XEX.
- Xenia — smoke test; физическая Freeboot/RGH/JTAG консоль остаётся release gate.
- Не объявлять новый XEX готовым до реального артефакта, SHA-256 и тестов на консоли.
