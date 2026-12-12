#ifndef GX_LIBRETRO_STATIC_CORE_BINDINGS_H
#define GX_LIBRETRO_STATIC_CORE_BINDINGS_H

#include <stdbool.h>

#include "libretro_host.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Bind the statically linked libretro core entry points into the host function
 * table. Returns false if the output pointer is NULL or the core API version
 * does not match the libretro headers used to compile this host.
 *
 * The core itself must be linked into the final title; this function does not
 * load a shared library and does not perform dynamic symbol lookup.
 */
bool gx_libretro_static_core_api_bind(gx_libretro_core_api *api);

#ifdef __cplusplus
}
#endif

#endif /* GX_LIBRETRO_STATIC_CORE_BINDINGS_H */
