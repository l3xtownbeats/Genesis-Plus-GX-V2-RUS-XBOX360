#include "video_settings.h"

#include <stddef.h>

static bool gx_video_aspect_ratio(gx_video_aspect_mode aspect,
                                  uint32_t *numerator,
                                  uint32_t *denominator)
{
    if (numerator == NULL || denominator == NULL)
        return false;

    switch (aspect) {
    case GX_VIDEO_ASPECT_4_3:
        *numerator = 4U;
        *denominator = 3U;
        return true;
    case GX_VIDEO_ASPECT_16_9:
        *numerator = 16U;
        *denominator = 9U;
        return true;
    default:
        return false;
    }
}

void gx_video_settings_init(gx_video_settings *settings)
{
    if (settings == NULL)
        return;

    settings->aspect = GX_VIDEO_ASPECT_4_3;
    settings->smoothing_enabled = false;
    settings->shader_profile = GX_VIDEO_SHADER_SHARP_BILINEAR;
}

bool gx_video_settings_set_aspect(gx_video_settings *settings,
                                  gx_video_aspect_mode aspect)
{
    uint32_t numerator;
    uint32_t denominator;

    if (settings == NULL ||
        !gx_video_aspect_ratio(aspect, &numerator, &denominator))
        return false;

    settings->aspect = aspect;
    return true;
}

bool gx_video_settings_set_smoothing(gx_video_settings *settings,
                                     bool enabled)
{
    if (settings == NULL)
        return false;

    settings->smoothing_enabled = enabled;
    return true;
}

bool gx_video_settings_set_shader_profile(
    gx_video_settings *settings, gx_video_shader_profile profile)
{
    if (settings == NULL || profile < GX_VIDEO_SHADER_PIXEL_PERFECT ||
        profile >= GX_VIDEO_SHADER_PROFILE_COUNT)
        return false;

    settings->shader_profile = profile;
    return true;
}

gx_video_sampler_filter gx_video_settings_get_sampler_filter(
    const gx_video_settings *settings)
{
    if (settings != NULL && settings->smoothing_enabled)
        return GX_VIDEO_SAMPLER_LINEAR;

    return GX_VIDEO_SAMPLER_POINT;
}

bool gx_video_settings_compute_viewport(const gx_video_settings *settings,
                                        uint32_t framebuffer_width,
                                        uint32_t framebuffer_height,
                                        gx_video_viewport *viewport)
{
    uint32_t aspect_numerator;
    uint32_t aspect_denominator;
    uint64_t width_lhs;
    uint64_t height_lhs;
    uint64_t viewport_width;
    uint64_t viewport_height;

    if (settings == NULL || viewport == NULL ||
        framebuffer_width == 0U || framebuffer_height == 0U ||
        !gx_video_aspect_ratio(settings->aspect,
                               &aspect_numerator, &aspect_denominator))
        return false;

    /* Compare ratios with 64-bit products to avoid overflow. */
    width_lhs = (uint64_t)framebuffer_width * aspect_denominator;
    height_lhs = (uint64_t)framebuffer_height * aspect_numerator;

    if (width_lhs > height_lhs) {
        viewport_height = framebuffer_height;
        viewport_width = (uint64_t)framebuffer_height *
                         aspect_numerator / aspect_denominator;
    } else {
        viewport_width = framebuffer_width;
        viewport_height = (uint64_t)framebuffer_width *
                          aspect_denominator / aspect_numerator;
    }

    if (viewport_width == 0U || viewport_height == 0U ||
        viewport_width > framebuffer_width ||
        viewport_height > framebuffer_height)
        return false;

    viewport->width = (uint32_t)viewport_width;
    viewport->height = (uint32_t)viewport_height;
    viewport->x = (framebuffer_width - viewport->width) / 2U;
    viewport->y = (framebuffer_height - viewport->height) / 2U;

    return true;
}

const char *gx_video_settings_aspect_label(gx_video_aspect_mode aspect)
{
    switch (aspect) {
    case GX_VIDEO_ASPECT_4_3:
        return "4:3 — оригинальный формат";
    case GX_VIDEO_ASPECT_16_9:
        return "16:9 — широкий экран";
    default:
        return "Неизвестный формат";
    }
}

const char *gx_video_settings_filter_label(bool smoothing_enabled)
{
    return smoothing_enabled
        ? "Сглаживание: ВКЛ (Linear / Original)"
        : "Сглаживание: ВЫКЛ (Point / Crisp)";
}
