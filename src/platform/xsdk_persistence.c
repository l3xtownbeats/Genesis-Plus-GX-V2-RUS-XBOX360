#include "xsdk_persistence.h"

#include <string.h>

bool gx_xsdk_persistence_init(gx_xsdk_persistence *persistence,
                              gx_libretro_host *host,
                              const char *config_path,
                              gx_xsdk_persistence_workspace *workspace)
{
    if (persistence == NULL || host == NULL || !host->initialized ||
        config_path == NULL || config_path[0] == '\0' ||
        workspace == NULL)
        return false;

    memset(persistence, 0, sizeof(*persistence));
    persistence->host = host;
    persistence->config_path = config_path;
    persistence->workspace = workspace;
    persistence->last_store_status = GX_CONFIG_NOT_FOUND;
    persistence->last_apply_status = GX_CONFIG_OK;
    gx_xsdk_storage_config_file_ops(&persistence->file_ops);
    persistence->ready = true;
    return true;
}

gx_config_status gx_xsdk_persistence_load(
    gx_xsdk_persistence *persistence)
{
    size_t value_count = 0U;
    gx_config_status store_status;
    gx_config_status apply_status;

    if (persistence == NULL || !persistence->ready ||
        persistence->host == NULL || persistence->workspace == NULL)
        return GX_CONFIG_INVALID_ARGUMENT;

    store_status = gx_config_store_load(
        &persistence->file_ops, persistence->config_path,
        persistence->workspace->scratch_buffer,
        sizeof(persistence->workspace->scratch_buffer),
        persistence->workspace->decoded_values,
        GX_CONFIG_MAX_PAIRS, &value_count);
    persistence->last_store_status = store_status;
    persistence->report.core_overrides = 0U;
    persistence->report.unknown_keys = 0U;
    persistence->report.invalid_values = 0U;
    persistence->report.truncated = false;

    if (store_status != GX_CONFIG_OK &&
        store_status != GX_CONFIG_RECOVERED_BACKUP) {
        persistence->last_apply_status = store_status;
        return store_status;
    }

    apply_status = gx_frontend_settings_codec_apply(
        persistence->host, persistence->workspace->decoded_values,
        value_count, persistence->workspace->core_overrides,
        GX_XSDK_PERSISTENCE_CORE_CAPACITY, &persistence->report);
    persistence->last_apply_status = apply_status;
    if (apply_status != GX_CONFIG_OK)
        return apply_status;

    persistence->dirty = false;
    return store_status;
}

void gx_xsdk_persistence_mark_dirty(void *context)
{
    gx_xsdk_persistence *persistence =
        (gx_xsdk_persistence *)context;

    if (persistence != NULL && persistence->ready)
        persistence->dirty = true;
}

bool gx_xsdk_persistence_is_dirty(
    const gx_xsdk_persistence *persistence)
{
    return persistence != NULL && persistence->ready &&
           persistence->dirty;
}

gx_config_status gx_xsdk_persistence_save(
    gx_xsdk_persistence *persistence)
{
    size_t pair_count = 0U;
    gx_config_status status;

    if (persistence == NULL || !persistence->ready ||
        persistence->host == NULL || persistence->workspace == NULL)
        return GX_CONFIG_INVALID_ARGUMENT;

    status = gx_frontend_settings_codec_collect(
        persistence->host,
        persistence->workspace->pairs,
        GX_CONFIG_MAX_PAIRS,
        persistence->workspace->core_overrides,
        GX_XSDK_PERSISTENCE_CORE_CAPACITY,
        persistence->workspace->core_key_storage,
        GX_XSDK_PERSISTENCE_CORE_CAPACITY,
        persistence->workspace->base_values,
        &pair_count, &persistence->report);
    if (status != GX_CONFIG_OK) {
        persistence->last_store_status = status;
        return status;
    }

    status = gx_config_store_save(
        &persistence->file_ops, persistence->config_path,
        persistence->workspace->pairs, pair_count,
        persistence->workspace->encode_buffer,
        sizeof(persistence->workspace->encode_buffer),
        persistence->workspace->scratch_buffer,
        sizeof(persistence->workspace->scratch_buffer));
    persistence->last_store_status = status;
    persistence->last_apply_status = GX_CONFIG_OK;
    if (status == GX_CONFIG_OK)
        persistence->dirty = false;

    return status;
}
