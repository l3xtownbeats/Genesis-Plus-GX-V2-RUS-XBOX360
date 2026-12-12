#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "video_settings.h"

static void test_default_settings_are_original_and_crisp(void)
{
    gx_video_settings settings;

    gx_video_settings_init(&settings);
    assert(settings.aspect == GX_VIDEO_ASPECT_4_3);
    assert(!settings.smoothing_enabled);
    assert(settings.shader_profile == GX_VIDEO_SHADER_SHARP_BILINEAR);
    assert(gx_video_settings_get_sampler_filter(&settings) ==
           GX_VIDEO_SAMPLER_POINT);
    assert(strcmp(gx_video_settings_aspect_label(settings.aspect),
                  "4:3 — оригинальный формат") == 0);
}

static void test_aspect_ratio_viewports_for_720p(void)
{
    gx_video_settings settings;
    gx_video_viewport viewport;

    gx_video_settings_init(&settings);
    assert(gx_video_settings_compute_viewport(
        &settings, 1280U, 720U, &viewport));
    assert(viewport.x == 160U);
    assert(viewport.y == 0U);
    assert(viewport.width == 960U);
    assert(viewport.height == 720U);

    assert(gx_video_settings_set_aspect(&settings, GX_VIDEO_ASPECT_16_9));
    assert(gx_video_settings_compute_viewport(
        &settings, 1280U, 720U, &viewport));
    assert(viewport.x == 0U);
    assert(viewport.y == 0U);
    assert(viewport.width == 1280U);
    assert(viewport.height == 720U);
}

static void test_aspect_ratio_viewports_for_1080p_and_4_3_display(void)
{
    gx_video_settings settings;
    gx_video_viewport viewport;

    gx_video_settings_init(&settings);
    assert(gx_video_settings_compute_viewport(
        &settings, 1920U, 1080U, &viewport));
    assert(viewport.x == 240U);
    assert(viewport.y == 0U);
    assert(viewport.width == 1440U);
    assert(viewport.height == 1080U);

    assert(gx_video_settings_set_aspect(&settings, GX_VIDEO_ASPECT_16_9));
    assert(gx_video_settings_compute_viewport(
        &settings, 1024U, 768U, &viewport));
    assert(viewport.x == 0U);
    assert(viewport.y == 96U);
    assert(viewport.width == 1024U);
    assert(viewport.height == 576U);
}

static void test_smoothing_switch_maps_to_native_sampler(void)
{
    gx_video_settings settings;

    gx_video_settings_init(&settings);
    assert(gx_video_settings_get_sampler_filter(&settings) ==
           GX_VIDEO_SAMPLER_POINT);
    assert(gx_video_settings_set_smoothing(&settings, true));
    assert(settings.smoothing_enabled);
    assert(gx_video_settings_get_sampler_filter(&settings) ==
           GX_VIDEO_SAMPLER_LINEAR);
    assert(strstr(gx_video_settings_filter_label(true), "ВКЛ") != NULL);

    assert(gx_video_settings_set_smoothing(&settings, false));
    assert(!settings.smoothing_enabled);
    assert(gx_video_settings_set_shader_profile(
        &settings, GX_VIDEO_SHADER_CRT_APERTURE));
    assert(settings.shader_profile == GX_VIDEO_SHADER_CRT_APERTURE);
    assert(gx_video_settings_get_sampler_filter(&settings) ==
           GX_VIDEO_SAMPLER_POINT);
    assert(strstr(gx_video_settings_filter_label(false), "ВЫКЛ") != NULL);
}

static void test_invalid_inputs_are_rejected(void)
{
    gx_video_settings settings;
    gx_video_viewport viewport;

    gx_video_settings_init(&settings);
    assert(!gx_video_settings_set_aspect(
        &settings, (gx_video_aspect_mode)99));
    assert(!gx_video_settings_compute_viewport(
        &settings, 0U, 720U, &viewport));
    assert(!gx_video_settings_compute_viewport(
        &settings, 1280U, 720U, NULL));
    assert(!gx_video_settings_set_smoothing(NULL, true));
    assert(!gx_video_settings_set_shader_profile(
        &settings, (gx_video_shader_profile)99));
    assert(!gx_video_settings_set_shader_profile(NULL,
        GX_VIDEO_SHADER_SHARP_BILINEAR));
    assert(gx_video_settings_get_sampler_filter(NULL) ==
           GX_VIDEO_SAMPLER_POINT);
}

int main(void)
{
    test_default_settings_are_original_and_crisp();
    test_aspect_ratio_viewports_for_720p();
    test_aspect_ratio_viewports_for_1080p_and_4_3_display();
    test_smoothing_switch_maps_to_native_sampler();
    test_invalid_inputs_are_rejected();
    puts("PASS: Xbox 360 aspect ratio and texture filtering settings");
    return 0;
}
