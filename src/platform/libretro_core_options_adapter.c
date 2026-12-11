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

static const struct retro_core_option_v2_category *gx_find_category(
    const struct retro_core_option_v2_category *categories,
    const char *key)
{
    size_t i;

    if (categories == NULL || key == NULL)
        return NULL;

    for (i = 0U; i < GX_LIBRETRO_MAX_CATEGORIES; ++i) {
        const struct retro_core_option_v2_category *category = &categories[i];

        if (category->key == NULL)
            return NULL;
        if (strcmp(category->key, key) == 0)
            return category;
    }

    return NULL;
}

static size_t gx_copy_option_values(
    gx_libretro_core_options_adapter *adapter,
    size_t index,
    const struct retro_core_option_v2_definition *selected,
    const struct retro_core_option_v2_definition *defaults)
{
    const struct retro_core_option_value *selected_values;
    const struct retro_core_option_value *default_values;
    size_t count = 0U;
    size_t i;
    bool terminated = false;

    selected_values = selected != NULL ? selected->values : NULL;
    default_values = defaults != NULL ? defaults->values : NULL;

    for (i = 0U;
         i < GX_LIBRETRO_MAX_OPTION_VALUES &&
         i < RETRO_NUM_CORE_OPTION_VALUES_MAX;
         ++i) {
        const char *value;
        const char *label;
        size_t j;

        if (selected_values == NULL || selected_values[i].value == NULL) {
            /* The local table may omit an option's value list entirely. */
            if (count == 0U && selected_values != default_values &&
                default_values != NULL && default_values[0].value != NULL) {
                selected_values = default_values;
                i = (size_t)-1;
                continue;
            }

            terminated = true;
            break;
        }

        value = selected_values[i].value;
        label = selected_values[i].label;

        if (label == NULL && default_values != NULL) {
            for (j = 0U;
                 j < GX_LIBRETRO_MAX_OPTION_VALUES &&
                 j < RETRO_NUM_CORE_OPTION_VALUES_MAX;
                 ++j) {
                if (default_values[j].value == NULL)
                    break;
                if (strcmp(default_values[j].value, value) == 0) {
                    label = default_values[j].label;
                    break;
                }
            }
        }

        adapter->value_text[index][count] = value;
        adapter->value_labels[index][count] = label;
        ++count;
    }

    /* Never silently truncate an option whose legal values exceed our bound. */
    return terminated ? count : 0U;
}

static bool gx_bind_selected_and_defaults(
    gx_libretro_core_options_adapter *adapter,
    const struct retro_core_options_v2 *selected,
    const struct retro_core_options_v2 *defaults)
{
    size_t i;

    if (adapter == NULL || defaults == NULL || defaults->definitions == NULL)
        return false;
    if (selected == NULL || selected->definitions == NULL)
        selected = defaults;

    memset(adapter, 0, sizeof(*adapter));
    adapter->categories = selected->categories;
    adapter->default_categories = defaults->categories;

    for (i = 0U; i < GX_LIBRETRO_MAX_SETTINGS; ++i) {
        const struct retro_core_option_v2_definition *us_definition =
            &defaults->definitions[i];
        const struct retro_core_option_v2_definition *local_definition;
        const struct retro_core_option_v2_definition *display_definition;
        const char *default_value = NULL;
        const char *label;
        const char *description;
        const char *category;
        size_t value_count;
        size_t j;

        if (us_definition->key == NULL)
            break;

        local_definition = gx_find_definition(selected, us_definition->key);
        display_definition = local_definition != NULL
                                 ? local_definition : us_definition;

        value_count = gx_copy_option_values(adapter, i,
                                             display_definition,
                                             us_definition);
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

        /* Libretro requires defaults from the US table; fallback is its first value. */
        if (default_value == NULL) {
            const char *us_first = us_definition->values[0].value;
            bool default_is_allowed = false;

            if (us_first == NULL)
                return false;

            for (j = 0U; j < value_count; ++j) {
                if (strcmp(adapter->value_text[i][j], us_first) == 0) {
                    default_value = adapter->value_text[i][j];
                    default_is_allowed = true;
                    break;
                }
            }

            if (!default_is_allowed)
                default_value = adapter->value_text[i][0];
        }

        label = display_definition->desc_categorized != NULL
                    ? display_definition->desc_categorized
                    : display_definition->desc;
        if (label == NULL)
            label = us_definition->desc_categorized != NULL
                        ? us_definition->desc_categorized
                        : us_definition->desc;
        if (label == NULL)
            label = us_definition->key;

        description = display_definition->info_categorized != NULL
                          ? display_definition->info_categorized
                          : display_definition->info;
        if (description == NULL)
            description = us_definition->info_categorized != NULL
                              ? us_definition->info_categorized
                              : us_definition->info;

        category = display_definition->category_key != NULL
                       ? display_definition->category_key
                       : us_definition->category_key;

        adapter->sources[i].key = us_definition->key;
        adapter->sources[i].label = label;
        adapter->sources[i].description = description;
        adapter->sources[i].category = category;
        adapter->sources[i].values = adapter->value_text[i];
        adapter->sources[i].value_labels = adapter->value_labels[i];
        adapter->sources[i].value_count = value_count;
        adapter->sources[i].default_value = default_value;
    }

    if (i == GX_LIBRETRO_MAX_SETTINGS &&
        defaults->definitions[i].key != NULL)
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
    if (options == NULL || options->us == NULL)
        return false;

    return gx_bind_selected_and_defaults(adapter, options->local, options->us);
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
    const struct retro_core_option_v2_category *category;

    if (adapter == NULL || !adapter->ready || key == NULL)
        return NULL;

    category = gx_find_category(adapter->categories, key);
    if (category == NULL)
        category = gx_find_category(adapter->default_categories, key);
    return category != NULL ? category->desc : NULL;
}

const char *gx_libretro_core_options_category_info(
    const gx_libretro_core_options_adapter *adapter, const char *key)
{
    const struct retro_core_option_v2_category *category;

    if (adapter == NULL || !adapter->ready || key == NULL)
        return NULL;

    category = gx_find_category(adapter->categories, key);
    if (category == NULL)
        category = gx_find_category(adapter->default_categories, key);
    return category != NULL ? category->info : NULL;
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

size_t gx_libretro_core_options_export_overrides(
    const gx_libretro_core_options_adapter *adapter,
    gx_core_setting_override *overrides,
    size_t capacity,
    bool *truncated)
{
    if (adapter == NULL || !adapter->ready) {
        if (truncated != NULL)
            *truncated = false;
        return 0U;
    }

    return gx_core_settings_export_overrides(
        &adapter->model, overrides, capacity, truncated);
}

gx_core_settings_status gx_libretro_core_options_import_overrides(
    gx_libretro_core_options_adapter *adapter,
    const gx_core_setting_override *overrides,
    size_t override_count,
    gx_core_settings_import_report *report)
{
    if (adapter == NULL || !adapter->ready)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;

    return gx_core_settings_import_overrides(
        &adapter->model, overrides, override_count, report);
}
