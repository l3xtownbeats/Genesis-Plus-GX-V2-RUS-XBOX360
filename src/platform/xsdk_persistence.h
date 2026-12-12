#ifndef GX_XSDK_PERSISTENCE_H
#define GX_XSDK_PERSISTENCE_H

#include <stdbool.h>

#include "frontend_settings_codec.h"
#include "xsdk_storage.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Maximum encoded settings size for GX_CONFIG_MAX_PAIRS records, including
 * worst-case %HH expansion of all GX_CONFIG_VALUE_MAX-sized values.
 */
enum { GX_XSDK_PERSISTENCE_BUFFER_BYTES = 90 * 1024 };

enum {
    GX_XSDK_PERSISTENCE_CORE_CAPACITY =
        GX_CONFIG_MAX_PAIRS - GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT
};

/*
 * Keep this workspace in static storage or a long-lived heap allocation,
 * never on the Xbox title stack. Save and load reuse the scratch buffer.
 */
typedef struct gx_xsdk_persistence_workspace {
    gx_config_pair pairs[GX_CONFIG_MAX_PAIRS];
    gx_core_setting_override core_overrides[
        GX_XSDK_PERSISTENCE_CORE_CAPACITY];
    char core_key_storage[GX_XSDK_PERSISTENCE_CORE_CAPACITY]
                         [GX_CONFIG_KEY_MAX];
    char base_values[GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT]
                    [GX_CONFIG_VALUE_MAX];
    char encode_buffer[GX_XSDK_PERSISTENCE_BUFFER_BYTES];
    char scratch_buffer[GX_XSDK_PERSISTENCE_BUFFER_BYTES];
    gx_config_value decoded_values[GX_CONFIG_MAX_PAIRS];
} gx_xsdk_persistence_workspace;

typedef struct gx_xsdk_persistence {
    gx_libretro_host *host;
    const char *config_path;
    gx_xsdk_persistence_workspace *workspace;
    gx_config_file_ops file_ops;
    gx_frontend_settings_codec_report report;
    gx_config_status last_store_status;
    gx_config_status last_apply_status;
    bool dirty;
    bool ready;
} gx_xsdk_persistence;

/* Bind the host, settings file path (e.g. "game:\\settings.cfg") and workspace. */
bool gx_xsdk_persistence_init(gx_xsdk_persistence *persistence,
                              gx_libretro_host *host,
                              const char *config_path,
                              gx_xsdk_persistence_workspace *workspace);

/*
 * Load after Core Options V2 has been registered. A recovered backup is
 * applied and reported as GX_CONFIG_RECOVERED_BACKUP.
 */
gx_config_status gx_xsdk_persistence_load(
    gx_xsdk_persistence *persistence);

/* Menu callback: mark dirty only. This function performs no file I/O. */
void gx_xsdk_persistence_mark_dirty(void *context);
bool gx_xsdk_persistence_is_dirty(
    const gx_xsdk_persistence *persistence);

/*
 * Explicit save point: settings-page exit or the user selecting Save.
 * Performs synchronous file I/O; never call from retro_run/input/video callbacks.
 */
gx_config_status gx_xsdk_persistence_save(
    gx_xsdk_persistence *persistence);

#ifdef __cplusplus
}
#endif

#endif /* GX_XSDK_PERSISTENCE_H */
