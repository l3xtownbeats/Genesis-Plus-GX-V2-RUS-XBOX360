#ifndef GX_LAUNCHER_STATE_STORE_H
#define GX_LAUNCHER_STATE_STORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rom_catalog.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { GX_LAUNCHER_STATE_BUFFER_BYTES = 32768 };

uint64_t gx_launcher_state_path_key(const char *path);
bool gx_launcher_state_encode(const gx_rom_entry *entries,
                              const bool *favorites,
                              const uint64_t *last_played,
                              size_t count,
                              char *buffer, size_t capacity,
                              size_t *written);
bool gx_launcher_state_decode(const char *buffer, size_t length,
                              const gx_rom_entry *entries,
                              bool *favorites, uint64_t *last_played,
                              size_t count);

#ifdef __cplusplus
}
#endif
#endif
