#include "libretro_core_options_adapter.h"

#include <string.h>

static const struct retro_core_option_v2_definition *gx_find_definition(
    const struct retro_core_options_v2 *options,
    const char *key)
{
    size_t i;

    if (options == NULL || options->definitions == NULL || key == NULL)
        return NULL;

    for (i = 0U; i < GX_LIBRETRO_MAX_SETTINGS; ++i) {
        const struct retro_core_option_v2_definition *definition =
            &options->definitions[i];

        if (definition->key == NULL)
            return NULL;
        if (strcmp(definition->key, key) == 0)
            return definition;
    }

    return NULL;
}

static bool gx_bind_selected_and_defaults(
    gx_libretro_core_options_adapter *adapter,
    const struct retro_core_options_v2 *selected,
    const struct retro_core_options_v2 *defaults)
{
    size_t i;

    if (adapter == NULL || selected == NULL || selected->definitions == NULL ||
        defaults == NULL || defaults->definitions == NULL)
        return false;

    memset(adapter, 0, sizeof(*adapter));
    adapter->categories = selected->categories;

    for (i = 0U; i < GX_LIBRETRO_MAX_SETTINGS; ++i) {
        const struct retro_core_option_v2_definition *definition =
            &selected->definitions[i];
        const struct retro_core_option_v2_definition *us_definition;
        const char *default_value = NULL;
        const char *label;
        const char *description;
        size_t value_count = 0U;
        size_t j;

        if (definition->key == NULL)
            break;

        us_definition = gx_find_definition(defaults, definition->key);
        if (us_definition == NULL)
            return false;

        for (j = 0U; j < RETRO_NUM_CORE_OPTION_VALUES_MAX; ++j) {
            const struct retro_core_option_value *value = &definition->values[j];
            if (value->value == NULL)
                break;

            adapter->value_text[i][value_count] = value->value;
            adapter->value_labels[i][value_count] = value->label;
            ++value_count;
        }

        if (value_count == 0U)
            return false;

        if (us_definition->default_value != NULL) {
            for (j = 0U; j < value_count; ++j) {
                if (strcmp(adapter->value_text[i][j],
                           us_definition->default_value) == 0) {
                    default_value = adapter->value_text[i][j];
                    break;
                }
            }
        }

        /* Libretro specifies the first legal value as fallback default. */
        if (default_value == NULL)
            default_value = adapter->value_text[i][0];

        label = definition->desc_categorized != NULL
                    ? definition->desc_categorized
                    : definition->desc;
        if (label == NULL)
            label = definition->key;

        description = definition->info_categorized != NULL
                          ? definition->info_categorized
                          : definition->info;

        adapter->sources[i].key = definition->key;
        adapter->sources[i].label = label;
        adapter->sources[i].description = description;
        adapter->sources[i].category = definition->category_key;
        adapter->sources[i].values = adapter->value_text[i];
        adapter->sources[i].value_labels = adapter->value_labels[i];
        adapter->sources[i].value_count = value_count;
        adapter->sources[i].default_value = default_value;
    }

    if (i == GX_LIBRETRO_MAX_SETTINGS &&
        selected->definitions[i - 1U].key != NULL)
        return false;

    adapter->option_count = i;
    if (gx_core_settings_init(&adapter->model, adapter->sources,
                              adapter->states, adapter->option_count) !=
        GX_CORE_SETTINGS_OK)
        return false;

    adapter->ready = true;
    return true;
}

bool gx_libretro_core_options_bind(
    gx_libretro_core_options_adapter *adapter,
    const struct retro_core_options_v2 *options)
{
    return gx_bind_selected_and_defaults(adapter, options, options);
}

bool gx_libretro_core_options_bind_intl(
    gx_libretro_core_options_adapter *adapter,
    const struct retro_core_options_v2_intl *options)
{
    const struct retro_core_options_v2 *selected;

    if (options == NULL || options->us == NULL)
        return false;

    selected = options->local != NULL ? options->local : options->us;
    return gx_bind_selected_and_defaults(adapter, selected, options->us);
}

const char *gx_libretro_core_options_get_variable(
    const gx_libretro_core_options_adapter *adapter, const char *key)
{
    if (adapter == NULL || !adapter->ready)
        return NULL;
    return gx_core_settings_get_value(&adapter->model, key);
}

const char *gx_libretro_core_options_get_label(
    const gx_libretro_core_options_adapter *adapter, size_t index)
{
    const gx_core_setting_source *source;

    if (adapter == NULL || !adapter->ready)
        return NULL;

    source = gx_core_settings_get_source(&adapter->model, index);
    return source != NULL ? source->label : NULL;
}

const char *gx_libretro_core_options_get_value_label(
    const gx_libretro_core_options_adapter *adapter, size_t index)
{
    if (adapter == NULL || !adapter->ready)
        return NULL;
    return gx_core_settings_get_value_label(&adapter->model, index);
}

const char *gx_libretro_core_options_category_label(
    const gx_libretro_core_options_adapter *adapter, const char *key)
{
    size_t i;

    if (adapter == NULL || !adapter->ready || adapter->categories == NULL ||
        key == NULL)
        return NULL;

    for (i = 0U; i < GX_LIBRETRO_MAX_SETTINGS; ++i) {
        const struct retro_core_option_v2_category *category =
            &adapter->categories[i];
        if (category->key == NULL)
            return NULL;
        if (strcmp(category->key, key) == 0)
            return category->desc;
    }
    return NULL;
}

const char *gx_libretro_core_options_category_info(
    const gx_libretro_core_options_adapter *adapter, const char *key)
{
    size_t i;

    if (adapter == NULL || !adapter->ready || adapter->categories == NULL ||
        key == NULL)
        return NULL;

    for (i = 0U; i < GX_LIBRETRO_MAX_SETTINGS; ++i) {
        const struct retro_core_option_v2_category *category =
            &adapter->categories[i];
        if (category->key == NULL)
            return NULL;
        if (strcmp(category->key, key) == 0)
            return category->info;
    }
    return NULL;
}

size_t gx_libretro_core_options_count(
    const gx_libretro_core_options_adapter *adapter)
{
    return adapter != NULL && adapter->ready ? adapter->option_count : 0U;
}

gx_core_settings_status gx_libretro_core_options_set_value(
    gx_libretro_core_options_adapter *adapter, const char *key, const char *value)
{
    if (adapter == NULL || !adapter->ready)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;
    return gx_core_settings_set_value(&adapter->model, key, value);
}

gx_core_settings_status gx_libretro_core_options_cycle(
    gx_libretro_core_options_adapter *adapter, size_t index, int delta)
{
    if (adapter == NULL || !adapter->ready)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;
    return gx_core_settings_cycle(&adapter->model, index, delta);
}

gx_core_settings_status gx_libretro_core_options_reset_category(
    gx_libretro_core_options_adapter *adapter, const char *category)
{
    if (adapter == NULL || !adapter->ready)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;
    return gx_core_settings_reset_category(&adapter->model, category);
}

gx_core_settings_status gx_libretro_core_options_reset_all(
    gx_libretro_core_options_adapter *adapter)
{
    if (adapter == NULL || !adapter->ready)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;
    return gx_core_settings_reset_all(&adapter->model);
}

bool gx_libretro_core_options_take_update(
    gx_libretro_core_options_adapter *adapter)
{
    if (adapter == NULL || !adapter->ready)
        return false;
    return gx_core_settings_take_values_changed(&adapter->model);
}
