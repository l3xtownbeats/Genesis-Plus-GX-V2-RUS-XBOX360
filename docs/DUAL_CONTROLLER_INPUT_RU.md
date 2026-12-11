# Два контроллера Xbox 360 — реализация input path

## Модули

- `src/input/controller_mapping.h/.c`: переносимое преобразование одного snapshot в один libretro joypad port;
- `src/platform/xsdk_input.h/.c`: платформенный XSDK/XAM poll двух пользовательских слотов.

## Поток ввода

На каждом кадре host вызывает `gx_xsdk_input_poll()` один раз. Функция:
1. Один раз читает `XamInputGetState(0, 0, ...)` для первого геймпада.
2. Один раз читает `XamInputGetState(1, 0, ...)` для второго геймпада.
3. Преобразует каждый snapshot отдельно: slot 0 → libretro port 0; slot 1 → port 1.
4. На том же P1 snapshot обновляет L3+R3 quick-menu state machine.
5. Все последующие `input_state` запросы читают кэш и не вызывают XamInputGetState повторно.

Если контроллер отключён или не отвечает, его snapshot очищается в ноль; следующий успешный poll автоматически восстанавливает подключение. Состояние P1 не копируется в P2.

## Раскладка Genesis

- Xbox A → libretro B / Genesis B.
- Xbox B → libretro A / Genesis C.
- Xbox Y → libretro X / Genesis Y.
- Xbox X → libretro Y / Genesis A.
- LB/RB → libretro L/R / Genesis X/Z в 6-кнопочном режиме.
- Back/Start → Select (Mode) / Start.
- D-pad — направления.
- LT/RT — libretro L2/R2 digital threshold 64/255.
- L3/R3 не передаются в игру: зарезервированы под Quick Menu.

SELECT/Back не подменяется горячей клавишей. START остаётся игровой кнопкой.

Аналоговые оси сохраняются без deadzone/smoothing в snapshot; Y инвертирован в libretro convention (positive down). Core получает штатные запросы к port 0/1.

## Host-тесты платформенного адаптера

Тестовая заглушка tests/fakes/xsdk/xsdk/kernel.h имитирует только структуру INPUT_STATE, константы кнопок и XamInputGetState. Она используется исключительно в host test target. Производственная сборка обязана включать настоящий xenosworks/xsdk/include/xsdk/kernel.h.

xsdk_input_adapter_test проверяет:
- ровно один XamInputGetState вызов для каждого слота на один poll;
- отсутствие повторных опросов при чтении закэшированных портов;
- независимое преобразование P1/P2 и разные аналоговые оси;
- немедленное L3+R3 срабатывание и latch/re-arm;
- запрет повторного hotkey при частичном отпускании;
- блокировку core до полного отпускания после закрытия панели;
- очистку только отключённого порта.

Это тест логики с mock XAM, а не аппаратный тест Xbox 360.

## Ограничения

- Этот commit добавляет host-testable mapping и платформенный XSDK adapter; он пока не встроен в новый runtime/XEX.
- Реальное XInput user slot 1, disconnect/reconnect, одновременное нажатие, совместимость с конкретной Genesis раскладкой требуют теста на железе.
- Модуль не создаёт физические 0 ms; он не добавляет отдельные input threads, повторный polling, debounce или очередь игровых нажатий.
