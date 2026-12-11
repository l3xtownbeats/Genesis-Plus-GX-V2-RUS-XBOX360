#ifndef GX_SHADER_QUALITY_POLICY_H
#define GX_SHADER_QUALITY_POLICY_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum gx_shader_filter {
    GX_SHADER_FILTER_NEAREST = 0
} gx_shader_filter;

typedef struct gx_shader_quality_profile {
    const char *id;
    const char *label;
    const char *shader_path;
    gx_shader_filter filter;
    bool video_smooth;
    bool preserve_core_aspect_ratio;
    unsigned pass_count;
    unsigned lut_count;
    bool requires_fbo;
} gx_shader_quality_profile;

/*
 * Strict allowlist for the Xbox 360 shader menu.
 *
 * Only the direct stock.cg path with nearest-neighbour sampling is approved.
 * Unvalidated effects are intentionally absent rather than shown as selectable.
 * The file path is accepted only as the exact relative path below; callers must
 * not build paths from user input.
 */
size_t gx_shader_quality_profile_count(void);
const gx_shader_quality_profile *gx_shader_quality_profile_at(size_t index);
const gx_shader_quality_profile *gx_shader_quality_profile_default(void);
const gx_shader_quality_profile *gx_shader_quality_profile_find(
    const char *profile_id);
bool gx_shader_quality_shader_path_approved(const char *shader_path);

#ifdef __cplusplus
}
#endif

#endif /* GX_SHADER_QUALITY_POLICY_H */
