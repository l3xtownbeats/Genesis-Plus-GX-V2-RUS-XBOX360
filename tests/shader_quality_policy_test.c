#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "shader_quality_policy.h"

static void test_approved_xenos_profiles(void)
{
    static const char *const ids[] = {
        "pixel_perfect",
        "sharp_bilinear",
        "bilinear",
        "crt",
        "crt_aperture",
        "lcd_grid"
    };
    static const char *const paths[] = {
        NULL,
        "src/graphics/shaders/smas_sharp_bilinear_xenos.frag",
        "src/graphics/shaders/smas_bilinear_xenos.frag",
        "src/graphics/shaders/smas_crt_xenos.frag",
        "src/graphics/shaders/smas_crt_aperture_xenos.frag",
        "src/graphics/shaders/smas_lcd_grid_xenos.frag"
    };
    size_t i;

    assert(gx_shader_quality_profile_count() == 6U);
    for (i = 0U; i < 6U; ++i) {
        const gx_shader_quality_profile *profile =
            gx_shader_quality_profile_at(i);
        assert(profile != NULL);
        assert(strcmp(profile->id, ids[i]) == 0);
        assert(profile->shader_path == paths[i] ||
               (profile->shader_path != NULL && paths[i] != NULL &&
                strcmp(profile->shader_path, paths[i]) == 0));
        assert(profile->preserve_core_aspect_ratio);
        assert(profile->pass_count == (i == 0U ? 0U : 1U));
        assert(profile->lut_count == 0U);
        assert(!profile->requires_fbo);
        assert(gx_shader_quality_profile_find(ids[i]) == profile);
        if (i > 0U)
            assert(gx_shader_quality_shader_path_approved(paths[i]));
    }
    assert(gx_shader_quality_profile_default() ==
           gx_shader_quality_profile_at(1U));
    assert(strcmp(gx_shader_quality_profile_default()->id,
                  "sharp_bilinear") == 0);
    assert(gx_shader_quality_profile_at(6U) == NULL);
}

static void test_unvalidated_and_pc_only_effects_stay_hidden(void)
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
        "CRT-Royale/crt-royale.cg",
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

static void test_invalid_queries_are_rejected(void)
{
    assert(gx_shader_quality_profile_find(NULL) == NULL);
    assert(gx_shader_quality_profile_find("Pixel_Perfect") == NULL);
    assert(!gx_shader_quality_shader_path_approved(NULL));
    assert(!gx_shader_quality_shader_path_approved("stock.cg"));
}

int main(void)
{
    test_approved_xenos_profiles();
    test_unvalidated_and_pc_only_effects_stay_hidden();
    test_invalid_queries_are_rejected();
    puts("PASS: approved Xenos shader profile policy tests");
    return 0;
}
