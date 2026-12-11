#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "shader_quality_policy.h"

static void test_only_pixel_perfect_profile_is_visible(void)
{
    const gx_shader_quality_profile *profile;

    assert(gx_shader_quality_profile_count() == 1U);
    profile = gx_shader_quality_profile_at(0U);
    assert(profile != NULL);
    assert(profile == gx_shader_quality_profile_default());
    assert(strcmp(profile->id, "pixel_perfect") == 0);
    assert(strcmp(profile->shader_path, "media/shaders/stock.cg") == 0);
    assert(profile->filter == GX_SHADER_FILTER_NEAREST);
    assert(!profile->video_smooth);
    assert(profile->preserve_core_aspect_ratio);
    assert(profile->pass_count == 1U);
    assert(profile->lut_count == 0U);
    assert(!profile->requires_fbo);
    assert(gx_shader_quality_profile_at(1U) == NULL);
}

static void test_unvalidated_and_softening_effects_are_hidden(void)
{
    static const char *const hidden_profiles[] = {
        "crt_caligari",
        "scale2xplus",
        "hq2x",
        "xbr",
        "xbrz",
        "crt_royale",
        "ntsc",
        "scalefx",
        "bicubic",
        "hq4x"
    };
    static const char *const hidden_paths[] = {
        "CRT/CRT-caligari.cg",
        "Scalex/scale2xplus.cg",
        "HQx/hq2x.cg",
        "xBR/xbr.cg",
        "CRT-Royale/ crt-royale.cg",
        "media/shaders/old/stock.cg",
        "../media/shaders/stock.cg",
        "media/shaders/stock.cgp",
        "media/shaders/user.cg"
    };
    size_t i;

    for (i = 0U; i < sizeof(hidden_profiles) / sizeof(hidden_profiles[0]); ++i)
        assert(gx_shader_quality_profile_find(hidden_profiles[i]) == NULL);

    for (i = 0U; i < sizeof(hidden_paths) / sizeof(hidden_paths[0]); ++i)
        assert(!gx_shader_quality_shader_path_approved(hidden_paths[i]));
}

static void test_exact_stock_path_is_the_only_approved_path(void)
{
    assert(gx_shader_quality_profile_find("pixel_perfect") != NULL);
    assert(gx_shader_quality_profile_find(NULL) == NULL);
    assert(gx_shader_quality_profile_find("Pixel_Perfect") == NULL);
    assert(gx_shader_quality_shader_path_approved("media/shaders/stock.cg"));
    assert(!gx_shader_quality_shader_path_approved("stock.cg"));
    assert(!gx_shader_quality_shader_path_approved(NULL));
}

int main(void)
{
    test_only_pixel_perfect_profile_is_visible();
    test_unvalidated_and_softening_effects_are_hidden();
    test_exact_stock_path_is_the_only_approved_path();
    puts("PASS: Xbox 360 maximum-clarity shader policy tests");
    return 0;
}
