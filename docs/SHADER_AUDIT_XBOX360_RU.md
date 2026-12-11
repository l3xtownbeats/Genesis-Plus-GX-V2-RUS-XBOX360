# Xbox 360 — строгий отбор графики Genesis Plus GX

**Решение:** убрать из пользовательского меню все неподтверждённые, размывающие и тяжёлые шейдеры. В текущем allowlist остаётся один профиль максимальной чёткости.

## Оставить

| Параметр | Значение |
|---|---|
| Профиль | `pixel_perfect` |
| Режим | `stock.cg` / прямой вывод |
| Фильтрация | Nearest / Point |
| Video smoothing | Off |
| Масштабирование | Integer scale, когда укладывается в экран |
| Соотношение сторон | Сохранять исходное 4:3; не растягивать кадр |
| Дополнительные проходы | 0 |
| LUT / texture imports | 0 |
| FBO / history buffers | Не использовать |

Приоритет — исходная детализация пиксель-арта Mega Drive/Genesis: ровные пиксельные границы, отсутствие bilinear blur, ringing, ореолов и искусственного размягчения.

## Удалить из меню и не включать в curated-пакет

Полностью скрыть из выбора пользователя:

- CRT, phosphor, scanline, NTSC и composite-эффекты;
- HQ2x/HQ4x/HQx и прочие мягкие интерполяционные варианты;
- Scale2x/Scale2xPlus, ScaleFX и edge-smoothing варианты;
- xBR/xBRZ и тяжёлые edge-adaptive цепочки;
- bicubic, blur, sharpen с ореолами и комбинированные фильтры;
- Royale и многопроходные CRT-цепочки;
- любые пресеты с несколькими проходами, LUT, imports, float/sRGB FBO, history textures или mipmaps;
- тестовые, benchmark, old, backup, duplicate и специализированные 4K/6x варианты.

Никакие из перечисленных эффектов не должны отображаться как доступные или рекомендованные на Xbox 360.

## Реализация в исходниках

Добавлен строгий allowlist:

- `src/graphics/shader_quality_policy.h`
- `src/graphics/shader_quality_policy.c`
- `tests/shader_quality_policy_test.c`

В меню допускается ровно один ID — `pixel_perfect`. Неизвестный preset ID и любой shader path, кроме точного `media/shaders/stock.cg`, отклоняются. Профиль фиксирует Nearest, `video_smooth=false`, один прямой проход, без LUT и FBO.

CI собирает модуль с `-Wall -Wextra -Wpedantic -Werror` и проверяет, что CRT/HQx/Scale2x/xBR, неизвестные пути и traversal paths не попадают в allowlist.

## Ограничение текущего репозитория

В Git-дереве текущей ветки нет каталога `media/shaders` и самих исходников `.cg/.cgp`. Поэтому здесь реально удалён мусор из **доступного меню/allowlist**, но нельзя честно заявить о физическом удалении файлов из исходного RAR или старого релизного архива, которого в этой ветке нет.

Для физической очистки пакета нужно отдельно открыть исходный архив и изменить только его `media/shaders`, не трогая XEX, ROM, XUI, savefiles и savestates.

## Release gate

Даже единственный профиль остаётся кандидатом до проверки существования `stock.cg`, компиляции точной версией XDK/D3DX и запуска на Xbox 360. При отсутствии файла или ошибке компиляции использовать прямой nearest-sampled renderer path без shader preset. Не возвращать другие эффекты ради количества опций.
