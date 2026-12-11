# Единый Libretro host — архитектура связи ядра с Xbox frontend

## Файлы

- src/platform/libretro_host.h
- src/platform/libretro_host.c

## Задачи host

Host принимает таблицу стандартных libretro entry points и host I/O callbacks. Это позволяет статически связать реальный Genesis Plus GX core с тем же callback слоем, который проверяется в host tests; динамическая загрузка DLL/SO на Xbox 360 не требуется.

На старте host:
1. Инициализирует два входных слота и L3+R3 state machine.
2. Устанавливает environment, video, audio и input callbacks.
3. Вызывает retro_init.
4. Получает retro_system_info и retro_system_av_info.
5. Сохраняет valid_extensions и need_fullpath из реального core.
6. Загружает ROM только по полному пути, потому что закреплённый Genesis Plus GX сообщает need_fullpath=true.

## Environment callback

Поддержано:
- Core Options API v2;
- SET_CORE_OPTIONS_V2 и SET_CORE_OPTIONS_V2_INTL;
- GET_VARIABLE и GET_VARIABLE_UPDATE;
- GET_SYSTEM_DIRECTORY и GET_SAVE_DIRECTORY;
- GET_LANGUAGE;
- SET_PIXEL_FORMAT для 0RGB1555, RGB565 и XRGB8888;
- GET_CAN_DUPE;
- GET_INPUT_BITMASKS;
- GET_LOG_INTERFACE;
- SET_MESSAGE;
- SET_GEOMETRY и SET_SYSTEM_AV_INFO;
- SET_CONTROLLER_INFO и SET_INPUT_DESCRIPTORS (описания принимаются; навигация обрабатывается host UI).

Неизвестные environment commands возвращают false. Это намеренно: не объявлять неподдерживаемый VFS, rumble, hardware rendering или другие интерфейсы как реализованные.

## Ввод и пауза

Host вручную вызывает парный XSDK poll перед retro_run. Это необходимо, чтобы распознать L3+R3 до начала эмуляции текущего кадра. Затем core input_poll callback не выполняет второй опрос, а input_state читает кэш port 0/1.

Если L3+R3 открыло меню или комбинация ещё не отпущена после закрытия:
- retro_run не вызывается;
- последний кадр может оставаться на экране для pause overlay;
- P1/P2 input не продвигается в core;
- после полного отпускания host снова допускает retro_run.

При обычном кадре все core input queries читают уже полученные snapshot. Дополнительный polling и debounce не добавляются.

## Видео и звук

Callbacks передают данные в platform sinks:
- video: pointer, width, height, pitch и текущий libretro pixel format;
- audio: interleaved stereo PCM, frames count;
- logging и core message — в host UI/log layer.

Сам Xenos GPU presenter и аппаратный аудиодрайвер остаются платформенными модулями. Этот host bridge их не подменяет.

## Статус

Модуль — callback bridge; он ещё не слинкован с библиотекой Genesis Plus GX в Xbox .xex и не проверен на RGH/JTAG. Реальный XEX требует таблицу указателей на pinned core symbols, XSDK video/audio sinks, target build и hardware tests.
