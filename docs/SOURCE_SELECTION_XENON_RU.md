# Выбор исходной базы Genesis Plus GX для Xbox 360

## Решение

**Основное эмуляционное ядро — официальный Genesis Plus GX от Eke-Eke**, фиксированный commit:
`2499cd3e3d1d8b7d0130d8b2825adb4cc608b2c0` (11 ноября 2026).

У него в `Makefile.libretro` есть специальная цель **Xbox 360 / Xenon**:
- `platform=xenon`;
- статическая библиотека `genesis_plus_gx_libretro_xenon360.a`;
- `xenon-gcc` и `xenon-ar`;
- `__LIBXENON__`, `ALT_RENDER`;
- big-endian определения PowerPC Xenon;
- `STATIC_LINKING=1`.

Это наиболее прямое техническое соответствие нашей целевой платформе среди перечисленных источников. Ядро можно собирать отдельно как статическую библиотеку, но эта цель сама по себе **не собирает XEX**: отдельно нужны совместимый RetroArch/XUI frontend, XDK link configuration и XEX packaging.

Ссылки на точные исходники:
- [Зафиксированный официальный source commit](https://github.com/ekeeke/Genesis-Plus-GX/tree/2499cd3e3d1d8b7d0130d8b2825adb4cc608b2c0)
- [Xenon Makefile.libretro](https://github.com/ekeeke/Genesis-Plus-GX/blob/2499cd3e3d1d8b7d0130d8b2825adb4cc608b2c0/Makefile.libretro)
- [Core libretro API](https://github.com/ekeeke/Genesis-Plus-GX/blob/2499cd3e3d1d8b7d0130d8b2825adb4cc608b2c0/libretro/libretro.c)

## Сравнение четырёх источников

| Источник | Лучшее применение | Почему не брать целиком |
|---|---|---|
| **Eke-Eke Genesis Plus GX (official)** | **Главное ядро эмуляции**: официальный актуальный код + Xenon build target | Не содержит готового нашего лаунчера/XEX frontend |
| **SMAS-Xbox-360** | Launcher UX: список/фокус/память выбора, вложенные меню, типы Action/Toggle/Choice/Slider и удобная навигация | Другой SNES core и другой Canvas/renderer; переносить UX-паттерны, не готовый renderer или input/backend |
| **OpenEmu GenesisPlus-Core v1.7.5.1** | Контрольный исторический snapshot ядра | Snapshot синхронизирован с upstream commit `a2931d1` от 11.09.2023; `GenPlusGameCore.m` и Xcode project — macOS-specific |
| **GXPlus360** | Сравнительная Xbox 360 reference-сборка на реальной приставке | Публичный Git tree содержит только README; release даёт `GXPlus360.rar`, но исходный build tree не опубликован |
| **Наш Genesis Plus GX V2 RUS XBOX360** | Существующий русский пакет, XEX/XUIB/assets/config как baseline и rollback | В выбранном RAR нет полного C/C++ frontend source/build project именно этой версии |

## Как используем источники

### 1. Официальный Genesis Plus GX

Взять core source из зафиксированного commit, а не Objective-C wrapper OpenEmu. Сохранить libretro API, callbacks, options, загрузку ROM, SRAM/savestate, audio/video и input. Собирать статическую Xenon библиотеку; затем интегрировать её в выбранный Xbox 360 frontend. Зафиксировать commit, toolchain и флаги, не использовать плавающий master в reproducible builds.

Текущий официальный репозиторий обновлялся 11.11.2026; это более свежая и ближе к авторскому upstream база, чем snapshot OpenEmu 2023 года.

### 2. RetroArch/XUI frontend

Оставить XDK/XUI event loop, input polling, audio/video backend, libretro loader и callback architecture. Публичную ветку RetroArch/XDK использовать как ориентир для XUI controls и драйверов, но не выдавать её за доказанно совпадающий исходник нашего XEX. XUR/XUIB, control IDs, классы и callbacks нельзя заменять файлами чужой версии вслепую.

### 3. SMAS

Перенести только лучшие UX-паттерны:
- launcher и запоминание выбранной игры/позиции;
- список с единым focus model и контекстными действиями;
- вложенные страницы настроек;
- типы пунктов Action, Submenu, Toggle, Choice, Slider, Label, Separator;
- короткие пояснения, явные Save/Cancel и безопасное сохранение config.

Не копировать SNES core, game-preview instances, D3D11/SDL renderer или их input backend. В Genesis Plus GX библиотека должна использовать XUI list и текущую логику RetroArch, а не новый чужой рендерер.

### 4. GXPlus360

Релиз `Release` заявляет Genesis Plus GX 1.7.5 для Xbox 360 и содержит архив `GXPlus360.rar`. Использовать его как **reference binary**: после получения архива сохранить оригинал/хеш, инвентаризировать XEX/config/assets и сравнить на одной и той же RGH/JTAG консоли загрузку ROM, режимы видео, звук и ввод. Не подменять наш XEX/XUIB чужими бинарниками до сравнения и не считать пакет исходным проектом — Git tree содержит только README.

### 5. OpenEmu

Использовать tag v1.7.5.1 только как дополнительную историческую точку сравнения. Его core snapshot синхронизирован с upstream commit `a2931d161f017a0614426bb01ce33a4d2f250260` от 11.09.2023. Objective-C файл, Xcode project, Cocoa/OpenEmu integration и macOS packaging в Xbox 360 сборку не переносить.

## SELECT, Player 2 и input latency

В официальном Genesis Plus GX SELECT преобразуется в `INPUT_MODE` для шестикнопочного Mega Drive controller. Поэтому:
- SELECT можно назначить контекстной панели **в лаунчере**;
- in-game Quick Menu по умолчанию открывать через R3;
- SELECT оставить необязательной альтернативой с явным предупреждением, что игра может потерять кнопку Mode;
- XInput slot 0 должен поступать в libretro port 0, slot 1 — в port 1;
- P1 и P2 должны быть независимыми, без зеркалирования;
- не добавлять gameplay debounce, smoothing или input queue;
- сканирование ROM, загрузку обложек и запись config не выполнять в игровом/input потоке.

Цель — нулевая дополнительная задержка от нового UI, а не обещание физического 0 мс. Реальный input-to-photon измеряется на приставке и дисплее.

## Графика

Базовый профиль: `stock.cg` плюс point filtering (`video_smooth=false`) ради точных пикселей и минимальной дополнительной нагрузки. Это надёжный default, не заявление об универсально лучшем художественном фильтре.

CRT-Caligari, Scale2xPlus и HQ2x остаются кандидатами, пока не прошли target Xenon/XDK compile и тест frame pacing на RGH/JTAG. Пресеты с неподдержанными проходами, LUT/import или FBO не показывать как рабочие. VSync и аудиобуферы не менять вслепую.

## Лицензия

Официальный Genesis Plus GX использует специальную **некоммерческую** лицензию: исходный код и производные нельзя продавать или использовать в коммерческом продукте/деятельности. При распространении изменённой версии требуется включить полный соответствующий исходный код и соблюсти уведомления/условия лицензии. Перед релизом сохранить LICENSE и credits. Это краткое техническое предупреждение, не юридическая консультация.

## Проверенные ограничения текущего пакета

GitHub Actions audit run `48822617950` успешно проверил исходный RAR: в нём есть готовый `default.xex`, XUIB, cfg, ROM examples и assets, но нет полного native C/C++ frontend source/build project. 68 файлов-кандидатов из source manifest оказались только shader files из `media/shaders`, а не код эмулятора.

Значит, ядро теперь выбрано, и у него есть Xenon build target, но новый XEX ещё не собран. Для него нужны:
1. Xenon toolchain и сборка официальной core static library.
2. Точная или заново подтверждённая Xbox 360 RetroArch/XUI frontend source revision и XDK build config.
3. Совместная статическая линковка core + frontend, проверка ABI/endian/memory/filesystem/XInput/video/audio.
4. XUR/XUIB, собранные совместимым XDK XUI compiler.
5. Acceptance matrix на настоящей RGH/JTAG.

До успешной сборки и физических тестов исходный XEX остаётся неизменным fallback.
