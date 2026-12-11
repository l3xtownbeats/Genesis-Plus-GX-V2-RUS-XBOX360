# Адаптер настроек из Libretro Core Options V2

## Исходные модули

- src/platform/libretro_core_options_adapter.h
- src/platform/libretro_core_options_adapter.c
- src/settings/core_settings_model.h/.c

Платформенный адаптер принимает реальные структуры libretro:
- retro_core_options_v2;
- retro_core_options_v2_intl.

Он переводит определения в обобщённую модель настроек. UI получает label, description, category, все разрешённые значения и локализованные value labels. Для каждого значения проверяется, что оно присутствует в списке core. Неизвестные опции не создаются и не могут быть записаны обратно в core.

Для intl-таблицы выбираются local labels/category, если local существует; default value всегда берётся из US table, как требует libretro. Если default не найден среди текущих разрешённых значений, используется первый разрешённый вариант.

## Как подключать к libretro environment callback

В callback frontend должен:
1. Вернуть Core Options API version 2 на RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION.
2. На RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2 вызвать gx_libretro_core_options_bind().
3. На RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL вызвать gx_libretro_core_options_bind_intl().
4. На RETRO_ENVIRONMENT_GET_VARIABLE вернуть gx_libretro_core_options_get_variable().
5. На RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE вернуть gx_libretro_core_options_take_update().

Вызовы GET_VARIABLE должны читать из одной и той же модели; не создавать отдельное копирование конфигурации, которое может отставать от UI. При изменении значения в настройках модель помечает update flag, затем core прочитает обновлённые значения через стандартный libretro callback на следующем retro_run().

## Ограничения

Модуль использует libretro.h из подключаемого Genesis Plus GX source tree и пока не включён в host-side CI, где core source tree отсутствует. Его target compile должен пройти после bootstrap pinned core source. Реализация environment callback и сам UI ещё должны быть интегрированы в production host/XEX.
