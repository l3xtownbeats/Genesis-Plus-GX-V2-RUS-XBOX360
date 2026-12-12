#include "shader_quality_policy.h"

#include <string.h>

static const gx_shader_quality_profile gx_approved_profiles[] = {
    {
        "pixel_perfect",
        "Pixel Perfect — максимальная чёткость",
        NULL,
        GX_SHADER_FILTER_NEAREST,
        false,
        true,
        0U,
        0U,
        false
    },
    {
        "sharp_bilinear",
        "Sharp Bilinear — чёткое масштабирование",
        "src/graphics/shaders/smas_sharp_bilinear_xenos.frag",
        GX_SHADER_FILTER_SHARP_BILINEAR,
        true,
        true,
        1U,
        0U,
        false
    },
    {
        "bilinear",
        "Bilinear — мягкое сглаживание",
        "src/graphics/shaders/smas_bilinear_xenos.frag",
        GX_SHADER_FILTER_BILINEAR,
        true,
        true,
        1U,
        0U,
        false
    },
    {
        "crt",
        "CRT — кинескоп и скан-линии",
        "src/graphics/shaders/smas_crt_xenos.frag",
        GX_SHADER_FILTER_CRT,
        true,
        true,
        1U,
        0U,
        false
    },
    {
        "crt_aperture",
        "CRT Aperture — RGB-решётка",
        "src/graphics/shaders/smas_crt_aperture_xenos.frag",
        GX_SHADER_FILTER_CRT_APERTURE,
        true,
        true,
        1U,
        0U,
        false
    },
    {
        "lcd_grid",
        "LCD Grid — портативный экран",
        "src/graphics/shaders/smas_lcd_grid_xenos.frag",
        GX_SHADER_FILTER_LCD_GRID,
        true,
        true,
        1U,
        0U,
        false
    },
    {
        "crt_lottes",
        "CRT Lottes — лёгкий CRT / ЭКСПЕРИМЕНТАЛЬНЫЙ",
        "src/graphics/shaders/crt_lottes_xenos.frag",
        GX_SHADER_FILTER_CRT_LOTTES,
        true,
        true,
        1U,
        0U,
        false
    },
    {
        "crt_aperture_lite",
        "CRT Aperture Lite — лёгкая RGB-маска / ЭКСПЕРИМЕНТАЛЬНЫЙ",
        "src/graphics/shaders/crt_aperture_xenos.frag",
        GX_SHADER_FILTER_CRT_APERTURE_LITE,
        true,
        true,
        1U,
        0U,
        false
    },
    {
        "lcd_handheld",
        "LCD Handheld — пиксельная сетка / ЭКСПЕРИМЕНТАЛЬНЫЙ",
        "src/graphics/shaders/lcd_handheld_xenos.frag",
        GX_SHADER_FILTER_LCD_HANDHELD,
        true,
        true,
        1U,
        0U,
        false
    },
    {
        "sharp_bilinear_lite",
        "Sharp Bilinear Lite — чёткое масштабирование / ЭКСПЕРИМЕНТАЛЬНЫЙ",
        "src/graphics/shaders/sharp_bilinear_xenos.frag",
        GX_SHADER_FILTER_SHARP_BILINEAR_LITE,
        true,
        true,
        1U,
        0U,
        false
    }
};

size_t gx_shader_quality_profile_count(void)
{
    return sizeof(gx_approved_profiles) / sizeof(gx_approved_profiles[0]);
}

const gx_shader_quality_profile *gx_shader_quality_profile_at(size_t index)
{
    if (index >= gx_shader_quality_profile_count())
        return NULL;

    return &gx_approved_profiles[index];
}

const gx_shader_quality_profile *gx_shader_quality_profile_default(void)
{
    return &gx_approved_profiles[1];
}

const gx_shader_quality_profile *gx_shader_quality_profile_find(
    const char *profile_id)
{
    size_t i;

    if (profile_id == NULL)
        return NULL;

    for (i = 0U; i < gx_shader_quality_profile_count(); ++i) {
        if (strcmp(gx_approved_profiles[i].id, profile_id) == 0)
            return &gx_approved_profiles[i];
    }

    return NULL;
}

bool gx_shader_quality_shader_path_approved(const char *shader_path)
{
    size_t i;

    if (shader_path == NULL)
        return false;

    for (i = 0U; i < gx_shader_quality_profile_count(); ++i) {
        if (gx_approved_profiles[i].shader_path != NULL &&
            strcmp(gx_approved_profiles[i].shader_path, shader_path) == 0)
            return true;
    }

    return false;
}
