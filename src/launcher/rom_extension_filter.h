#ifndef GX_ROM_EXTENSION_FILTER_H
#define GX_ROM_EXTENSION_FILTER_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Returns true when file_path has an extension in valid_extensions.
 * valid_extensions uses the libretro convention: "bin|gen|md|...".
 * Matching is ASCII case-insensitive and accepts either slash style.
 */
bool gx_rom_extension_is_supported(const char *file_path,
                                   const char *valid_extensions);

#ifdef __cplusplus
}
#endif

#endif /* GX_ROM_EXTENSION_FILTER_H */
