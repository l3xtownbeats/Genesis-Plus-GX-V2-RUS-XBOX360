# Конфигурация лаунчера — кодек и безопасная запись

## Реализованные модули

- src/settings/config_store.h
- src/settings/config_store.c
- tests/config_store_test.c

Формат:
- заголовок GXCFG/1;
- пары key=value, разделённые переводом строки;
- спецсимволы %, =, табуляция и управляющие байты кодируются как %HH;
- завершающая строка CRC32=XXXXXXXX;
- CRC32 считается по заголовку и всем строкам параметров до footer.

Ограничения фиксированы: 128 пар, ключ до 95 символов и значение до 191 байта. Ключи ограничены ASCII-символами [A-Za-z0-9_.-]; значения сохраняют UTF-8. Дубликаты ключей запрещаются.

## Защищённое сохранение

Вызов gx_config_store_save() принимает файловые callbacks от host:
1. Кодирует конфигурацию в caller-provided buffer.
2. Записывает settings.cfg.tmp.
3. Читает временный файл обратно и сравнивает байты до коммита.
4. Удаляет прежнюю settings.cfg.bak.
5. Перемещает текущий settings.cfg в settings.cfg.bak.
6. Переименовывает tmp в основной файл.
7. При сбое последнего rename пытается восстановить backup на основной путь.

Файловые операции отделены интерфейсом gx_config_file_ops: это позволяет подключить точный XSDK/FATX backend без предположений о семантике rename/remove в чужой libc.

## Восстановление

gx_config_store_load() проверяет CRC основного файла. Если файл отсутствует или испорчен, проверяет .bak. Возвращает GX_CONFIG_RECOVERED_BACKUP, чтобы UI/лог могли показать, что загрузилась предыдущая версия, а не скрывать восстановление.

Это recoverable two-rename workflow, а не гарантия атомарности при физическом отключении питания: target backend должен корректно закрывать/flush файловые записи и испытать поведение переименования на используемом FATX/USB устройстве.

## Поток исполнения

Кодек не вызывает файловый ввод-вывод. Save/load следует выполнять только в меню настроек/при запуске frontend, не в игровом кадре и не в input poll. Буферы передавать из статической/heap памяти, не размещать несколько больших массивов на стеке Xbox title.

## Проверки

Host tests проверяют round-trip, UTF-8, символы-разделители, CRC mismatch, неверные и повторяющиеся ключи, backup recovery и rollback при отказе второго rename.

Пока не написан конкретный XSDK FATX callback implementation, и формат не подключён к persistent RetroArch/XEX config. Этот модуль — проверяемая платформа-независимая основа для последующей интеграции.


## Связь живых настроек host с конфигом

Добавлен адаптер:
- `src/settings/frontend_settings_codec.h`
- `src/settings/frontend_settings_codec.c`
- `tests/frontend_settings_codec_test.c`

Он собирает в единый набор конфигурации:
- `video.aspect`: строго `4:3` или `16:9`;
- `video.smoothing`: строго `0` или `1` (Point/Nearest либо Linear/Bilinear);
- `input.deadzone`: целое число 0–50;
- `core.<libretro option key>`: только пользовательские Core Options overrides, без дублирования значений по умолчанию.

API не выделяет память, не держит глобальное изменяемое состояние и получает все рабочие массивы от вызывающего кода. Сохранение подключается так: собрать pairs через `gx_frontend_settings_codec_collect()`, затем передать их в `gx_config_store_save()`. Восстановление: загрузить и проверить файл через `gx_config_store_load()`, затем вызвать `gx_frontend_settings_codec_apply()` после регистрации таблицы Core Options V2.

Неизвестные ключи и некорректные значения пропускаются с отдельными счётчиками; допустимые значения применяются. Если буфер не вмещает все Core Options overrides, экспорт возвращает `GX_CONFIG_BUFFER_TOO_SMALL`, а не молча теряет часть пользовательских настроек.

**Текущая граница:** сериализатор и round-trip проверены host CI. Добавлен адаптер `src/platform/xsdk_storage.h/.c`, который связывает generic config callbacks с POSIX API pinned xSDK: `stat`, `fopen/fread/fwrite`, `fflush`, `fsync(fileno(...))`, `fclose`, `rename`, `unlink`. Поток записи обязательно делает flush и закрывает файл до последующего rename; ошибка любого этапа передаётся store как failure.

`tests/xsdk_storage_test.c` проверяет read/write/exists/rename/remove и полный config save/load через адаптер на host POSIX. Это проверяет код и контракт, но не является доказательством работы на физическом FATX-накопителе Xbox 360. Автоматический вызов save/load из production UI и испытание FATX после отключения питания ещё не завершены. Не называть это аппаратно проверенным persistent storage в XEX.

 
## Отложенный контроллер сохранения настроек

Добавлено:
- src/platform/xsdk_persistence.h/.c
- tests/xsdk_persistence_test.c

Контроллер объединяет:
1. gx_libretro_host — live video/input/core settings.
2. frontend_settings_codec — сбор и применение versioned config pairs.
3. config_store — CRC32, temp-file verify, backup и rollback.
4. xsdk_storage — POSIX/FATX callbacks pinned xSDK.

Поток UI: обработчик изменённого значения вызывает gx_xsdk_persistence_mark_dirty(). Это только устанавливает флаг и не делает файлового I/O. Затем на отдельной точке Save или при выходе из страницы приложение вызывает gx_xsdk_persistence_save(). На старте, после инициализации host и регистрации Core Options V2, вызывается gx_xsdk_persistence_load(). Восстановление из backup возвращает GX_CONFIG_RECOVERED_BACKUP.

Workspace содержит большие буферы и должен жить в static/heap storage — не размещать его на стеке Xbox title. Буфер сохранения выбран с запасом на worst-case %HH expansion до лимита 128 пар.

Host CI #205 собрал все targets с -Werror; CTest 17/17 прошёл. Тест persistence controller подтвердил dirty-only callback, explicit save, создание .bak и восстановление прежних значений при повреждённом основном файле.

**Не завершено:** вызов load при старте production XEX, подключение mark_dirty и explicit save к реальным callbacks меню, а также испытание файловых операций на физическом FATX накопителе. Host POSIX-тест не является аппаратным FATX-тестом.
