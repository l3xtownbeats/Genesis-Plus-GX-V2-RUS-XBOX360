#ifndef GX_XSDK_STORAGE_H
#define GX_XSDK_STORAGE_H

#include "config_store.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Bind the pinned xSDK POSIX/FATX filesystem functions to the portable
 * config-store interface. All file handles are closed before rename/unlink.
 *
 * The adapter performs synchronous I/O and must only be called during
 * frontend startup or from a settings/menu action, never from retro_run(),
 * the video callback, or controller polling.
 */
void gx_xsdk_storage_config_file_ops(gx_config_file_ops *ops);

#ifdef __cplusplus
}
#endif

#endif /* GX_XSDK_STORAGE_H */
