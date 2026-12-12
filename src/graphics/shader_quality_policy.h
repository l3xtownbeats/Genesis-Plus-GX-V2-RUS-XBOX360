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
 * Strict allowlist for Xbox 360 renderer-quality profiles.
 *
 * The current build exposes a renderer-native Pixel Perfect profile:
 * Point/Nearest sampling, zero external shader passes, zero LUTs and no FBO.
 * GLSL source assets for pass-through, Scanlines and CRT are tracked and added
 * to the xSDK shader build. They are not yet loaded by the runtime renderer,
 * so no external effect is approved until container compilation, GPU pass
 * integration and Xbox 360 validation have succeeded.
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
