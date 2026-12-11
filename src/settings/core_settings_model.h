#ifndef GX_CORE_SETTINGS_MODEL_H
#define GX_CORE_SETTINGS_MODEL_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct gx_core_setting_source {
    const char *key;
    const char *label;
    const char *description;
    const char *category;
    const char *const *values;
    const char *const *value_labels;
    size_t value_count;
    const char *default_value;
} gx_core_setting_source;

typedef struct gx_core_setting_state {
    size_t selected_value;
    bool user_override;
} gx_core_setting_state;

typedef struct gx_core_setting_override {
    const char *key;
    const char *value;
} gx_core_setting_override;

typedef struct gx_core_settings_import_report {
    size_t applied;
    size_t unknown_keys;
    size_t invalid_values;
} gx_core_settings_import_report;

typedef struct gx_core_settings_model {
    const gx_core_setting_source *sources;
    gx_core_setting_state *states;
    size_t setting_count;
    bool values_changed;
} gx_core_settings_model;

typedef enum gx_core_settings_status {
    GX_CORE_SETTINGS_OK = 0,
    GX_CORE_SETTINGS_NOT_FOUND = 1,
    GX_CORE_SETTINGS_INVALID_ARGUMENT = -1,
    GX_CORE_SETTINGS_INVALID_VALUE = -2
} gx_core_settings_status;

/*
 * Bind descriptors produced from RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2.
 * Strings remain owned by the core; the frontend stores references only.
 */
gx_core_settings_status gx_core_settings_init(
    gx_core_settings_model *model,
    const gx_core_setting_source *sources,
    gx_core_setting_state *states,
    size_t setting_count);

const char *gx_core_settings_get_value(const gx_core_settings_model *model,
                                       const char *key);
const char *gx_core_settings_get_value_label(
    const gx_core_settings_model *model, size_t setting_index);
const gx_core_setting_source *gx_core_settings_get_source(
    const gx_core_settings_model *model, size_t setting_index);
const char *gx_core_settings_get_category(const gx_core_settings_model *model,
                                          size_t setting_index);
size_t gx_core_settings_count_category(const gx_core_settings_model *model,
                                       const char *category);
size_t gx_core_settings_category_item(const gx_core_settings_model *model,
                                       const char *category,
                                       size_t item_in_category);

gx_core_settings_status gx_core_settings_set_value(
    gx_core_settings_model *model, const char *key, const char *value);
gx_core_settings_status gx_core_settings_cycle(
    gx_core_settings_model *model, size_t setting_index, int delta);
gx_core_settings_status gx_core_settings_reset_category(
    gx_core_settings_model *model, const char *category);
gx_core_settings_status gx_core_settings_reset_all(
    gx_core_settings_model *model);
bool gx_core_settings_take_values_changed(gx_core_settings_model *model);
void gx_core_settings_clear_dirty(gx_core_settings_model *model);

/* Export only explicitly changed values; no default values are written. */
size_t gx_core_settings_export_overrides(
    const gx_core_settings_model *model,
    gx_core_setting_override *overrides,
    size_t capacity,
    bool *truncated);

/* Import recognized keys/values; unknown or obsolete keys are counted and skipped. */
gx_core_settings_status gx_core_settings_import_overrides(
    gx_core_settings_model *model,
    const gx_core_setting_override *overrides,
    size_t override_count,
    gx_core_settings_import_report *report);

#ifdef __cplusplus
}
#endif

#endif
