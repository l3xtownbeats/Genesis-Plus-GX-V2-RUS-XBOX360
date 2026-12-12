#ifndef GX_VIDEO_SETTINGS_H
#define GX_VIDEO_SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum gx_video_aspect_mode {
    GX_VIDEO_ASPECT_4_3 = 0,
    GX_VIDEO_ASPECT_16_9 = 1
} gx_video_aspect_mode;

typedef enum gx_video_sampler_filter {
    GX_VIDEO_SAMPLER_POINT = 0,
    GX_VIDEO_SAMPLER_LINEAR = 1
} gx_video_sampler_filter;

typedef enum gx_video_shader_profile {
    GX_VIDEO_SHADER_PIXEL_PERFECT = 0,
    GX_VIDEO_SHADER_SHARP_BILINEAR,
    GX_VIDEO_SHADER_BILINEAR,
    GX_VIDEO_SHADER_CRT,
    GX_VIDEO_SHADER_CRT_APERTURE,
    GX_VIDEO_SHADER_LCD_GRID,
    GX_VIDEO_SHADER_CRT_LOTTES,
    GX_VIDEO_SHADER_CRT_APERTURE_LITE,
    GX_VIDEO_SHADER_LCD_HANDHELD,
    GX_VIDEO_SHADER_SHARP_BILINEAR_LITE,
    GX_VIDEO_SHADER_PROFILE_COUNT
} gx_video_shader_profile;

typedef struct gx_video_settings {
    gx_video_aspect_mode aspect;
    bool smoothing_enabled;
    gx_video_shader_profile shader_profile;
} gx_video_settings;

typedef struct gx_video_viewport {
    uint32_t x;
    uint32_t y;
    uint32_t width;
    uint32_t height;
} gx_video_viewport;

/* Defaults: original 4:3 geometry and crisp Point filtering (smoothing Off). */
void gx_video_settings_init(gx_video_settings *settings);

bool gx_video_settings_set_aspect(gx_video_settings *settings,
                                  gx_video_aspect_mode aspect);
bool gx_video_settings_set_smoothing(gx_video_settings *settings,
                                     bool enabled);
bool gx_video_settings_set_shader_profile(
    gx_video_settings *settings, gx_video_shader_profile profile);

gx_video_sampler_filter gx_video_settings_get_sampler_filter(
    const gx_video_settings *settings);

/*
 * Compute a centred viewport which matches the selected output aspect.
 * 4:3 on a 16:9 display produces pillarboxes; 16:9 fills a 16:9 display.
 * The renderer scales the game frame into this viewport; 16:9 therefore
 * intentionally stretches a 4:3 Genesis frame unless the core supplies
 * genuine widescreen content.
 */
bool gx_video_settings_compute_viewport(const gx_video_settings *settings,
                                        uint32_t framebuffer_width,
                                        uint32_t framebuffer_height,
                                        gx_video_viewport *viewport);

const char *gx_video_settings_aspect_label(gx_video_aspect_mode aspect);
const char *gx_video_settings_filter_label(bool smoothing_enabled);

#ifdef __cplusplus
}
#endif

#endif /* GX_VIDEO_SETTINGS_H */
