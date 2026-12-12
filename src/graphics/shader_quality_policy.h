#ifndef GX_SHADER_QUALITY_POLICY_H
#define GX_SHADER_QUALITY_POLICY_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum gx_shader_filter {
    GX_SHADER_FILTER_NEAREST = 0,
    GX_SHADER_FILTER_SHARP_BILINEAR,
    GX_SHADER_FILTER_BILINEAR,
    GX_SHADER_FILTER_CRT,
    GX_SHADER_FILTER_CRT_APERTURE,
    GX_SHADER_FILTER_LCD_GRID,
    GX_SHADER_FILTER_CRT_LOTTES,
    GX_SHADER_FILTER_CRT_APERTURE_LITE,
    GX_SHADER_FILTER_LCD_HANDHELD,
    GX_SHADER_FILTER_SHARP_BILINEAR_LITE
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
 * Pixel Perfect remains the safe default. Five native Xenos shader variants
 * are approved for the single-pass runtime: Sharp Bilinear, Bilinear, CRT,
 * CRT Aperture Grille and LCD Grid. Hardware performance validation remains
 * a separate release gate; no multi-pass or PC-only preset is approved.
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
