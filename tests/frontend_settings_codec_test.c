#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "frontend_settings_codec.h"

uint32_t XamInputGetState(uint32_t user_index, uint32_t flags,
                          INPUT_STATE *state)
{
    (void)user_index;
    (void)flags;
    if (state != NULL)
        memset(state, 0, sizeof(*state));
    return ERROR_INVALID_PARAMETER;
}

static void init_host(gx_libretro_host *host, bool with_core_options)
{
    static const char *const region_values[] = { "auto", "pal", "ntsc-u" };
    static const char *const region_labels[] = { "Auto", "PAL", "NTSC-U" };
    gx_libretro_core_options_adapter *adapter;

    memset(host, 0, sizeof(*host));
    host->initialized = true;
    gx_video_settings_init(&host->video_settings);
    gx_xsdk_input_init(&host->input);

    if (!with_core_options)
        return;

    adapter = &host->options;
    adapter->sources[0].key = "genesis_plus_gx_region_detect";
    adapter->sources[0].label = "System Region";
    adapter->sources[0].description = "System region.";
    adapter->sources[0].category = "system";
    adapter->sources[0].values = region_values;
    adapter->sources[0].value_labels = region_labels;
    adapter->sources[0].value_count = 3U;
    adapter->sources[0].default_value = "auto";

    assert(gx_core_settings_init(&adapter->model, adapter->sources,
                                 adapter->states, 1U) ==
           GX_CORE_SETTINGS_OK);
    adapter->option_count = 1U;
    adapter->ready = true;
}

static void test_collect_encode_decode_apply_round_trip(void)
{
    gx_libretro_host source_host;
    gx_libretro_host target_host;
    gx_config_pair pairs[8];
    gx_core_setting_override core_workspace[8];
    char core_keys[8][GX_CONFIG_KEY_MAX];
    char base_values[GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT][GX_CONFIG_VALUE_MAX];
    char encoded[4096];
    gx_config_value decoded[8];
    gx_frontend_settings_codec_report report;
    size_t pair_count = 0U;
    size_t encoded_bytes = 0U;
    size_t decoded_count = 0U;
    gx_core_setting_override apply_workspace[8];

    init_host(&source_host, true);
    assert(gx_libretro_host_set_video_aspect(
        &source_host, GX_VIDEO_ASPECT_16_9));
    assert(gx_libretro_host_set_video_smoothing(&source_host, true));
    assert(gx_libretro_host_set_video_shader_profile(
        &source_host, GX_VIDEO_SHADER_CRT_APERTURE));
    assert(gx_libretro_host_set_stick_deadzone(&source_host, 25U));
    source_host.ui_theme = 2U;
    source_host.ui_scale = 1U;
    assert(gx_libretro_host_set_option(
        &source_host, "genesis_plus_gx_region_detect", "pal") ==
        GX_CORE_SETTINGS_OK);

    assert(gx_frontend_settings_codec_collect(
        &source_host, pairs, 8U, core_workspace, 8U, core_keys, 8U,
        base_values, &pair_count, &report) == GX_CONFIG_OK);
    assert(pair_count == 7U);
    assert(report.core_overrides == 1U);
    assert(strcmp(pairs[0].key, "video.aspect") == 0);
    assert(strcmp(pairs[0].value, "16:9") == 0);
    assert(strcmp(pairs[1].value, "1") == 0);
    assert(strcmp(pairs[2].key, "video.shader") == 0);
    assert(strcmp(pairs[2].value, "4") == 0);
    assert(strcmp(pairs[3].value, "25") == 0);
    assert(strcmp(pairs[4].key, "ui.theme") == 0);
    assert(strcmp(pairs[4].value, "2") == 0);
    assert(strcmp(pairs[5].key, "ui.scale") == 0);
    assert(strcmp(pairs[5].value, "1") == 0);
    assert(strcmp(pairs[6].key, "core.genesis_plus_gx_region_detect") == 0);
    assert(strcmp(pairs[6].value, "pal") == 0);

    assert(gx_config_encode(pairs, pair_count, encoded, sizeof(encoded),
                            &encoded_bytes) == GX_CONFIG_OK);
    assert(gx_config_decode(encoded, encoded_bytes, decoded, 8U,
                            &decoded_count) == GX_CONFIG_OK);
    assert(decoded_count == 7U);

    init_host(&target_host, true);
    assert(gx_frontend_settings_codec_apply(
        &target_host, decoded, decoded_count, apply_workspace, 8U,
        &report) == GX_CONFIG_OK);
    assert(target_host.video_settings.aspect == GX_VIDEO_ASPECT_16_9);
    assert(target_host.video_settings.smoothing_enabled);
    assert(target_host.video_settings.shader_profile == GX_VIDEO_SHADER_CRT_APERTURE);
    assert(gx_libretro_host_get_stick_deadzone(&target_host) == 25U);
    assert(target_host.ui_theme == 2U);
    assert(target_host.ui_scale == 1U);
    assert(strcmp(gx_libretro_host_get_option(
        &target_host, "genesis_plus_gx_region_detect"), "pal") == 0);
    assert(report.core_overrides == 1U);
    assert(report.invalid_values == 0U);
    assert(report.unknown_keys == 0U);
}

static void test_invalid_and_unknown_values_are_skipped_safely(void)
{
    gx_libretro_host host;
    const gx_config_value values[] = {
        { "video.aspect", "8:5" },
        { "video.smoothing", "true" },
        { "video.shader", "99" },
        { "input.deadzone", "51" },
        { "input.unknown", "value" }
    };
    gx_frontend_settings_codec_report report;

    init_host(&host, false);
    assert(gx_frontend_settings_codec_apply(
        &host, values, 5U, NULL, 0U, &report) == GX_CONFIG_OK);
    assert(host.video_settings.aspect == GX_VIDEO_ASPECT_4_3);
    assert(!host.video_settings.smoothing_enabled);
    assert(host.video_settings.shader_profile == GX_VIDEO_SHADER_SHARP_BILINEAR);
    assert(gx_libretro_host_get_stick_deadzone(&host) == 0U);
    assert(report.invalid_values == 4U);
    assert(report.unknown_keys == 1U);
}

static void test_export_refuses_to_drop_core_overrides(void)
{
    gx_libretro_host host;
    gx_config_pair pairs[4];
    gx_core_setting_override core_workspace[1];
    char core_keys[1][GX_CONFIG_KEY_MAX];
    char base_values[GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT][GX_CONFIG_VALUE_MAX];
    gx_frontend_settings_codec_report report;
    size_t pair_count = 0U;

    init_host(&host, true);
    assert(gx_libretro_host_set_option(
        &host, "genesis_plus_gx_region_detect", "pal") ==
        GX_CORE_SETTINGS_OK);
    assert(gx_frontend_settings_codec_collect(
        &host, pairs, 4U, core_workspace, 0U, core_keys, 0U,
        base_values, &pair_count, &report) == GX_CONFIG_BUFFER_TOO_SMALL);
    assert(pair_count == 0U);
    assert(report.truncated);
}

int main(void)
{
    test_collect_encode_decode_apply_round_trip();
    test_invalid_and_unknown_values_are_skipped_safely();
    test_export_refuses_to_drop_core_overrides();
    puts("PASS: frontend settings codec tests");
    return 0;
}
