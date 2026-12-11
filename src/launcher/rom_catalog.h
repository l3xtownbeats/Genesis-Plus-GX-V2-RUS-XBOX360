#ifndef GX_ROM_CATALOG_H
#define GX_ROM_CATALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rom_extension_filter.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    GX_ROM_PATH_MAX = 512,
    GX_ROM_NAME_MAX = 256,
    GX_ROM_SCAN_MAX_DEPTH = 8
};

typedef struct gx_rom_entry {
    char path[GX_ROM_PATH_MAX];
    char name[GX_ROM_NAME_MAX];
    char description[512];
    char year[8];
    char developer[128];
    char publisher[128];
    char genre[96];
    uint64_t size_bytes;
} gx_rom_entry;

typedef enum gx_rom_scan_status {
    GX_ROM_SCAN_OK = 0,
    GX_ROM_SCAN_PARTIAL = 1,
    GX_ROM_SCAN_INVALID_ARGUMENT = -1,
    GX_ROM_SCAN_ROOT_ERROR = -2
} gx_rom_scan_status;

typedef struct gx_rom_scan_result {
    size_t count;
    size_t directories_visited;
    size_t unsupported_files_skipped;
    size_t path_errors;
    bool truncated;
} gx_rom_scan_result;

/*
 * Scans root recursively to max_depth (0 means root only), using the exact
 * extension string returned by retro_get_system_info(). No ROM file contents
 * are read. The caller owns entries and should scan into a temporary array
 * before replacing a previously valid library.
 *
 * capacity is the hard maximum number of returned items. If it is reached,
 * result.truncated is set and GX_ROM_SCAN_PARTIAL is returned.
 */
gx_rom_scan_status gx_rom_catalog_scan(
    const char *root,
    const char *valid_extensions,
    gx_rom_entry *entries,
    size_t capacity,
    unsigned max_depth,
    gx_rom_scan_result *result);

#ifdef __cplusplus
}
#endif

#endif /* GX_ROM_CATALOG_H */
