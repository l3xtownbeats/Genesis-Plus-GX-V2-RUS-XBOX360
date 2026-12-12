#ifndef GX_LIBRETRO_CORE_OPTIONS_ADAPTER_H
#define GX_LIBRETRO_CORE_OPTIONS_ADAPTER_H

#include <stdbool.h>
#include <stddef.h>

#include <libretro.h>

#include "core_settings_model.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    /* Pinned Genesis Plus GX has 60 definitions and at most 41 values. */
    GX_LIBRETRO_MAX_SETTINGS = 64,
    GX_LIBRETRO_MAX_CATEGORIES = 32,
    GX_LIBRETRO_MAX_OPTION_VALUES = 48
};

typedef struct gx_libretro_core_options_adapter {
    gx_core_setting_source sources[GX_LIBRETRO_MAX_SETTINGS];
    gx_core_setting_state states[GX_LIBRETRO_MAX_SETTINGS];
    const char *value_text[GX_LIBRETRO_MAX_SETTINGS][GX_LIBRETRO_MAX_OPTION_VALUES];
    const char *value_labels[GX_LIBRETRO_MAX_SETTINGS][GX_LIBRETRO_MAX_OPTION_VALUES];
    const struct retro_core_option_v2_category *categories;
    const struct retro_core_option_v2_category *default_categories;
    gx_core_settings_model model;
    size_t option_count;
    bool ready;
} gx_libretro_core_options_adapter;

/* Bind one Core Options V2 table. Definitions and strings stay core-owned. */
bool gx_libretro_core_options_bind(
    gx_libretro_core_options_adapter *adapter,
    const struct retro_core_options_v2 *options);

/*
 * Bind localized V2 tables. Localized labels/categories are preferred when
 * available; default values are always sourced from the US table per API.
 */
bool gx_libretro_core_options_bind_intl(
    gx_libretro_core_options_adapter *adapter,
    const struct retro_core_options_v2_intl *options);

const char *gx_libretro_core_options_get_variable(
    const gx_libretro_core_options_adapter *adapter, const char *key);
const char *gx_libretro_core_options_get_label(
    const gx_libretro_core_options_adapter *adapter, size_t index);
const char *gx_libretro_core_options_get_value_label(
    const gx_libretro_core_options_adapter *adapter, size_t index);
const char *gx_libretro_core_options_category_label(
    const gx_libretro_core_options_adapter *adapter, const char *key);
const char *gx_libretro_core_options_category_info(
    const gx_libretro_core_options_adapter *adapter, const char *key);
size_t gx_libretro_core_options_count(const gx_libretro_core_options_adapter *adapter);

gx_core_settings_status gx_libretro_core_options_set_value(
    gx_libretro_core_options_adapter *adapter, const char *key, const char *value);
gx_core_settings_status gx_libretro_core_options_cycle(
    gx_libretro_core_options_adapter *adapter, size_t index, int delta);
gx_core_settings_status gx_libretro_core_options_reset_category(
    gx_libretro_core_options_adapter *adapter, const char *category);
gx_core_settings_status gx_libretro_core_options_reset_all(
    gx_libretro_core_options_adapter *adapter);
bool gx_libretro_core_options_take_update(
    gx_libretro_core_options_adapter *adapter);

/* Persist only non-default user overrides through the generic config codec. */
size_t gx_libretro_core_options_export_overrides(
    const gx_libretro_core_options_adapter *adapter,
    gx_core_setting_override *overrides,
    size_t capacity,
    bool *truncated);
gx_core_settings_status gx_libretro_core_options_import_overrides(
    gx_libretro_core_options_adapter *adapter,
    const gx_core_setting_override *overrides,
    size_t override_count,
    gx_core_settings_import_report *report);

#ifdef __cplusplus
}
#endif

#endif /* GX_LIBRETRO_CORE_OPTIONS_ADAPTER_H */
