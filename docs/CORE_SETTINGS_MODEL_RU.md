# Настройки Genesis Plus GX — модель на метаданных ядра

## Почему настройки строятся из core options

Официальный Genesis Plus GX передаёт структуру Core Options V2 через libretro environment callback. Каждая запись содержит key, название, описание, category, допустимые values и default_value. Frontend должен строить настройки из этих метаданных, а не придумывать несуществующие ручки.

В закреплённой ревизии ядра есть категории:
- system: система, регион, BIOS, BRAM, CD add-on и Lock-On;
- video: соотношение сторон, overscan, границы, NTSC/LCD фильтры, интерлейсинг, frameskip;
- audio: FM/PSG, стерео/моно, audio filter, preamp и CD/PCM volume;
- input: Light Gun, cursor, mouse;
- hacks: совместимость и экспериментальные параметры;
- channel_volume: расширенная регулировка отдельных звуковых каналов при включённой опции сборки.

Группы верхнего UI отображаются на русском; пустые категории не показываются. Настройки яркости/гаммы/насыщенности, фильтры RetroArch .cgp и произвольная смена дисплейного режима не должны показываться как core options, поскольку они не объявлены ядром. Renderer-specific настройки можно добавить позже отдельно, только после реализации backend.

## Реализованный переносимый код

- src/settings/core_settings_model.h/.c
- tests/core_settings_model_test.c

Модель предоставляет:
- чтение current value по key (для RETRO_ENVIRONMENT_GET_VARIABLE);
- точную проверку нового значения по списку allowed values;
- цикл по options с wrap-around;
- отображение категории и индексирование option внутри категории;
- reset выбранной категории и reset all;
- dirty/update flag (для RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE);
- отказ на дублирующихся ключах, невалидных вариантах и неверном default.

Структура источника хранит ссылки на строки core metadata; сами строки остаются во владении core. Модель не выполняет файловый ввод-вывод и не управляет UI.

## Не завершено

Нужно подключить адаптер Core Options V2 в retro_environment_t, затем передавать активную модель в UI до и после запуска игры. Сохранение config key/value и восстановление пользовательских overrides — следующий отдельный модуль. Переносимый unit test подтверждает модель данных, но не реальную работу всех options в XEX.
