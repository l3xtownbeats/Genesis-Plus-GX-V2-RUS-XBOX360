# Расширяемая библиотека шейдеров Xenos

## Что перенесено из SMAS

Используется проверенный принцип SMAS: специализированные shader variants вместо одного перегруженного universal shader; раздельные compile-time варианты эффектов; явный учёт sampler/LUT ресурсов; аппаратная проверка как отдельный release gate.

Существующие пять native Xenos фильтров Genesis остаются базовыми встроенными эффектами. Vulkan4Xenon runtime и PC Slang-пресеты SMAS не переносятся в xSDK/Xenos механически: это другой runtime и другой формат исполняемых shader assets.

## Реализация в этой ветке

Добавлен caller-owned каталог shader descriptors без встроенного лимита в пять записей. Вместимость задаётся frontend. Модуль C99 не выделяет память самостоятельно.

Preset задаёт последовательность проходов и intensity каждого прохода. Валидатор проверяет число проходов, неизвестные ID, LUT budget, необходимость промежуточного render target, диапазон intensity и требование аппаратной валидации. Пути ограничены src/graphics/shaders/*.frag; traversal отклоняется.

## Граница готовности

Добавленный каталог и валидатор — рабочий host-side компонент с unit tests. Это ещё не означает, что любой GLSL можно выполнить на Xenos, и пока не заменяет GxVideoOutput single-pass draw.

Следующий GPU этап: CMake-генерация контейнеров и реестра символов из shader manifest; загрузка контейнеров по ID; промежуточные XSDK textures с tiled layout; render-target resolve/fences; frame-time и pixel comparison; тест физической Xbox 360. До этого multi-pass не объявляется готовой функцией. Pixel Perfect остаётся безопасным bypass.
