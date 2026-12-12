#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "shader_quality_policy.h"

static void test_nine_native_profiles_are_registered(void)
{
    static const char *const ids[] = {
        "pixel_perfect",
        "sharp_bilinear",
        "bilinear",
        "crt",
        "crt_aperture",
        "lcd_grid",
        "crt_lottes",
        "crt_aperture_lite",
        "lcd_handheld",
        "sharp_bilinear_lite"
    };
    static const char *const shader_paths[] = {
        "src/graphics/shaders/smas_sharp_bilinear_xenos.frag",
        "src/graphics/shaders/smas_bilinear_xenos.frag",
        "src/graphics/shaders/smas_crt_xenos.frag",
        "src/graphics/shaders/smas_crt_aperture_xenos.frag",
        "src/graphics/shaders/smas_lcd_grid_xenos.frag",
        "src/graphics/shaders/crt_lottes_xenos.frag",
        "src/graphics/shaders/crt_aperture_xenos.frag",
        "src/graphics/shaders/lcd_handheld_xenos.frag",
        "src/graphics/shaders/sharp_bilinear_xenos.frag"
    };
    size_t i;

    assert(gx_shader_quality_profile_count() == 10U);
    assert(strcmp(gx_shader_quality_profile_default()->id,
                  "sharp_bilinear") == 0);

    for (i = 0U; i < sizeof(ids) / sizeof(ids[0]); ++i) {
        const gx_shader_quality_profile *profile =
            gx_shader_quality_profile_at(i);
        assert(profile != NULL);
        assert(strcmp(profile->id, ids[i]) == 0);
        assert(gx_shader_quality_profile_find(ids[i]) == profile);
    }

    assert(gx_shader_quality_profile_at(10U) == NULL);
    for (i = 0U; i < sizeof(shader_paths) / sizeof(shader_paths[0]); ++i)
        assert(gx_shader_quality_shader_path_approved(shader_paths[i]));
}

static void test_pc_only_and_unsafe_paths_are_not_approved(void)
{
    static const char *const hidden_profiles[] = {
        "crt_royale", "crt_guest_advanced", "xbr", "xbrz",
        "hq2x", "hq4x", "scalefx", "ntsc", "bicubic"
    };
    static const char *const hidden_paths[] = {
        "CRT/CRT-caligari.cg",
        "Scalex/scale2xplus.cg",
        "HQx/hq2x.cg",
        "xBR/xbr.cg",
        "CRT-Royale/crt-royale.cg",
        "../src/graphics/shaders/crt_lottes_xenos.frag",
        "src/graphics/shaders/../../escape.frag",
        "media/shaders/stock.cg",
        "media/shaders/stock.cgp"
    };
    size_t i;

    for (i = 0U; i < sizeof(hidden_profiles) / sizeof(hidden_profiles[0]); ++i)
        assert(gx_shader_quality_profile_find(hidden_profiles[i]) == NULL);

    for (i = 0U; i < sizeof(hidden_paths) / sizeof(hidden_paths[0]); ++i)
        assert(!gx_shader_quality_shader_path_approved(hidden_paths[i]));
}

static void test_lookup_is_case_sensitive_and_null_safe(void)
{
    assert(gx_shader_quality_profile_find(NULL) == NULL);
    assert(gx_shader_quality_profile_find("CRT") == NULL);
    assert(!gx_shader_quality_shader_path_approved(NULL));
}

int main(void)
{
    test_nine_native_profiles_are_registered();
    test_pc_only_and_unsafe_paths_are_not_approved();
    test_lookup_is_case_sensitive_and_null_safe();
    puts("PASS: nine registered native Xenos shader profiles");
    return 0;
}
