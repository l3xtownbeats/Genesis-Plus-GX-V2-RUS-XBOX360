#ifndef GX_FRONTEND_SETTINGS_CODEC_H
#define GX_FRONTEND_SETTINGS_CODEC_H

#include <stddef.h>

#include "config_store.h"
#include "libretro_host.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT = 3,
    GX_FRONTEND_SETTINGS_CORE_KEY_PREFIX_BYTES = 5
};

typedef struct gx_frontend_settings_codec_report {
    size_t core_overrides;
    size_t unknown_keys;
    size_t invalid_values;
    bool truncated;
} gx_frontend_settings_codec_report;

/*
 * Build deterministic config pairs from live host state.
 *
 * The caller owns every workspace buffer. Core option overrides are written
 * into core_workspace; prefixed config keys are written into core_key_storage.
 * base_values stores the three frontend values. No heap allocation or static
 * mutable storage is used.
 *
 * The resulting pairs can be passed directly to gx_config_store_save().
 */
gx_config_status gx_frontend_settings_codec_collect(
    const gx_libretro_host *host,
    gx_config_pair *pairs,
    size_t pair_capacity,
    gx_core_setting_override *core_workspace,
    size_t core_workspace_capacity,
    char (*core_key_storage)[GX_CONFIG_KEY_MAX],
    size_t core_key_capacity,
    char base_values[GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT][GX_CONFIG_VALUE_MAX],
    size_t *pair_count,
    gx_frontend_settings_codec_report *report);

/*
 * Apply decoded config values to an initialized host. Call after the core has
 * registered its Core Options V2 table. Unknown or invalid entries are skipped
 * and reported; valid entries still apply. Core override workspace is caller-
 * owned and can be reused after the call.
 */
gx_config_status gx_frontend_settings_codec_apply(
    gx_libretro_host *host,
    const gx_config_value *values,
    size_t value_count,
    gx_core_setting_override *core_workspace,
    size_t core_workspace_capacity,
    gx_frontend_settings_codec_report *report);

#ifdef __cplusplus
}
#endif

#endif /* GX_FRONTEND_SETTINGS_CODEC_H */
