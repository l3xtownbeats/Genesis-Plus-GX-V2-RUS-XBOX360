#include "core_settings_model.h"

#include <stdint.h>
#include <string.h>

static size_t gx_find_setting(const gx_core_settings_model *model,
                              const char *key)
{
    size_t i;

    if (model == NULL || key == NULL)
        return SIZE_MAX;

    for (i = 0U; i < model->setting_count; ++i) {
        const char *candidate = model->sources[i].key;
        if (candidate != NULL && strcmp(candidate, key) == 0)
            return i;
    }
    return SIZE_MAX;
}

static size_t gx_find_value(const gx_core_setting_source *source,
                            const char *value)
{
    size_t i;

    if (source == NULL || value == NULL || source->values == NULL)
        return SIZE_MAX;

    for (i = 0U; i < source->value_count; ++i) {
        if (source->values[i] != NULL && strcmp(source->values[i], value) == 0)
            return i;
    }
    return SIZE_MAX;
}

static bool gx_source_valid(const gx_core_setting_source *source)
{
    size_t i;

    if (source == NULL || source->key == NULL || source->key[0] == '\0' ||
        source->label == NULL || source->values == NULL ||
        source->value_count == 0U || source->default_value == NULL)
        return false;

    for (i = 0U; i < source->value_count; ++i) {
        if (source->values[i] == NULL)
            return false;
    }

    return gx_find_value(source, source->default_value) != SIZE_MAX;
}

gx_core_settings_status gx_core_settings_init(
    gx_core_settings_model *model,
    const gx_core_setting_source *sources,
    gx_core_setting_state *states,
    size_t setting_count)
{
    size_t i;

    if (model == NULL || (setting_count > 0U &&
        (sources == NULL || states == NULL)))
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;

    memset(model, 0, sizeof(*model));
    model->sources = sources;
    model->states = states;
    model->setting_count = setting_count;

    for (i = 0U; i < setting_count; ++i) {
        size_t default_index;
        size_t j;

        if (!gx_source_valid(&sources[i]))
            return GX_CORE_SETTINGS_INVALID_VALUE;

        for (j = 0U; j < i; ++j) {
            if (strcmp(sources[j].key, sources[i].key) == 0)
                return GX_CORE_SETTINGS_INVALID_VALUE;
        }

        default_index = gx_find_value(&sources[i], sources[i].default_value);
        states[i].selected_value = default_index;
        states[i].user_override = false;
    }

    return GX_CORE_SETTINGS_OK;
}

const char *gx_core_settings_get_value(const gx_core_settings_model *model,
                                       const char *key)
{
    const size_t index = gx_find_setting(model, key);
    const gx_core_setting_source *source;

    if (index == SIZE_MAX)
        return NULL;

    source = &model->sources[index];
    if (model->states[index].selected_value >= source->value_count)
        return source->default_value;

    return source->values[model->states[index].selected_value];
}

const gx_core_setting_source *gx_core_settings_get_source(
    const gx_core_settings_model *model, size_t setting_index)
{
    if (model == NULL || setting_index >= model->setting_count)
        return NULL;
    return &model->sources[setting_index];
}

const char *gx_core_settings_get_value_label(
    const gx_core_settings_model *model, size_t setting_index)
{
    const gx_core_setting_source *source =
        gx_core_settings_get_source(model, setting_index);
    size_t selected;

    if (source == NULL)
        return NULL;

    selected = model->states[setting_index].selected_value;
    if (source->value_labels == NULL || selected >= source->value_count ||
        source->value_labels[selected] == NULL)
        return gx_core_settings_get_value(model, source->key);
    return source->value_labels[selected];
}

const char *gx_core_settings_get_category(const gx_core_settings_model *model,
                                          size_t setting_index)
{
    const gx_core_setting_source *source =
        gx_core_settings_get_source(model, setting_index);
    return source != NULL && source->category != NULL ? source->category : "";
}

size_t gx_core_settings_count_category(const gx_core_settings_model *model,
                                       const char *category)
{
    size_t i;
    size_t count = 0U;

    if (model == NULL || category == NULL)
        return 0U;

    for (i = 0U; i < model->setting_count; ++i) {
        if (strcmp(gx_core_settings_get_category(model, i), category) == 0)
            ++count;
    }
    return count;
}

size_t gx_core_settings_category_item(const gx_core_settings_model *model,
                                      const char *category,
                                      size_t item_in_category)
{
    size_t i;

    if (model == NULL || category == NULL)
        return SIZE_MAX;

    for (i = 0U; i < model->setting_count; ++i) {
        if (strcmp(gx_core_settings_get_category(model, i), category) != 0)
            continue;
        if (item_in_category == 0U)
            return i;
        --item_in_category;
    }

    return SIZE_MAX;
}

gx_core_settings_status gx_core_settings_set_value(
    gx_core_settings_model *model, const char *key, const char *value)
{
    const size_t index = gx_find_setting(model, key);
    size_t value_index;

    if (model == NULL || key == NULL || value == NULL)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;
    if (index == SIZE_MAX)
        return GX_CORE_SETTINGS_NOT_FOUND;

    value_index = gx_find_value(&model->sources[index], value);
    if (value_index == SIZE_MAX)
        return GX_CORE_SETTINGS_INVALID_VALUE;

    if (model->states[index].selected_value != value_index) {
        model->states[index].selected_value = value_index;
        model->states[index].user_override = true;
        model->values_changed = true;
    }
    return GX_CORE_SETTINGS_OK;
}

gx_core_settings_status gx_core_settings_cycle(
    gx_core_settings_model *model, size_t setting_index, int delta)
{
    const gx_core_setting_source *source;
    size_t current;
    size_t next;

    if (model == NULL || setting_index >= model->setting_count)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;

    source = &model->sources[setting_index];
    if (source->value_count == 0U)
        return GX_CORE_SETTINGS_INVALID_VALUE;

    current = model->states[setting_index].selected_value;
    if (delta == 0)
        return GX_CORE_SETTINGS_OK;

    if (delta > 0) {
        const size_t amount = (size_t)delta % source->value_count;
        next = (current + amount) % source->value_count;
    } else {
        const size_t amount =
            ((size_t)(-(delta + 1)) + 1U) % source->value_count;
        next = (current + source->value_count - amount) % source->value_count;
    }

    if (next != current) {
        model->states[setting_index].selected_value = next;
        model->states[setting_index].user_override = true;
        model->values_changed = true;
    }

    return GX_CORE_SETTINGS_OK;
}

gx_core_settings_status gx_core_settings_reset_category(
    gx_core_settings_model *model, const char *category)
{
    size_t i;
    bool changed = false;

    if (model == NULL || category == NULL)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;

    for (i = 0U; i < model->setting_count; ++i) {
        const gx_core_setting_source *source = &model->sources[i];
        if (strcmp(gx_core_settings_get_category(model, i), category) != 0)
            continue;

        model->states[i].selected_value =
            gx_find_value(source, source->default_value);
        model->states[i].user_override = false;
        changed = true;
    }

    model->values_changed = model->values_changed || changed;
    return GX_CORE_SETTINGS_OK;
}

gx_core_settings_status gx_core_settings_reset_all(
    gx_core_settings_model *model)
{
    size_t i;

    if (model == NULL)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;

    for (i = 0U; i < model->setting_count; ++i) {
        const gx_core_setting_source *source = &model->sources[i];
        model->states[i].selected_value =
            gx_find_value(source, source->default_value);
        model->states[i].user_override = false;
    }

    model->values_changed = model->setting_count > 0U;
    return GX_CORE_SETTINGS_OK;
}

bool gx_core_settings_take_values_changed(gx_core_settings_model *model)
{
    bool changed;

    if (model == NULL)
        return false;

    changed = model->values_changed;
    model->values_changed = false;
    return changed;
}

void gx_core_settings_clear_dirty(gx_core_settings_model *model)
{
    if (model != NULL)
        model->values_changed = false;
}

size_t gx_core_settings_export_overrides(
    const gx_core_settings_model *model,
    gx_core_setting_override *overrides,
    size_t capacity,
    bool *truncated)
{
    size_t i;
    size_t count = 0U;

    if (truncated != NULL)
        *truncated = false;
    if (model == NULL || (capacity > 0U && overrides == NULL))
        return 0U;

    for (i = 0U; i < model->setting_count; ++i) {
        if (!model->states[i].user_override)
            continue;

        if (count >= capacity) {
            if (truncated != NULL)
                *truncated = true;
            break;
        }

        overrides[count].key = model->sources[i].key;
        overrides[count].value =
            gx_core_settings_get_value(model, model->sources[i].key);
        ++count;
    }

    return count;
}

gx_core_settings_status gx_core_settings_import_overrides(
    gx_core_settings_model *model,
    const gx_core_setting_override *overrides,
    size_t override_count,
    gx_core_settings_import_report *report)
{
    size_t i;

    if (report != NULL)
        memset(report, 0, sizeof(*report));

    if (model == NULL || (override_count > 0U && overrides == NULL) ||
        report == NULL)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;

    for (i = 0U; i < override_count; ++i) {
        gx_core_settings_status status;

        if (overrides[i].key == NULL || overrides[i].value == NULL) {
            ++report->invalid_values;
            continue;
        }

        status = gx_core_settings_set_value(
            model, overrides[i].key, overrides[i].value);

        if (status == GX_CORE_SETTINGS_OK)
            ++report->applied;
        else if (status == GX_CORE_SETTINGS_NOT_FOUND)
            ++report->unknown_keys;
        else
            ++report->invalid_values;
    }

    return GX_CORE_SETTINGS_OK;
}
