#include "shader_quality_policy.h"

#include <string.h>

#define GX_SHADER_STOCK_PATH "media/shaders/stock.cg"

static const gx_shader_quality_profile gx_approved_profiles[] = {
    {
        "pixel_perfect",
        "Pixel Perfect — максимальная чёткость",
        GX_SHADER_STOCK_PATH,
        GX_SHADER_FILTER_NEAREST,
        false,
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
    return &gx_approved_profiles[0];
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
        if (strcmp(gx_approved_profiles[i].shader_path, shader_path) == 0)
            return true;
    }

    return false;
}
