#include <assert.h>
#include <stdio.h>
#include <string.h>

#include <libretro.h>

#include "libretro_core_options_adapter.h"

static struct retro_core_option_v2_category us_categories[] = {
    { "system", "System", "System-wide options" },
    { "video", "Video", "Video options" },
    { NULL, NULL, NULL }
};

static struct retro_core_option_v2_category local_categories[] = {
    { "system", "Система", "Системные параметры" },
    { NULL, NULL, NULL }
};

static struct retro_core_option_v2_definition us_definitions[] = {
    {
        .key = "genesis_plus_gx_region_detect",
        .desc = "System Region",
        .desc_categorized = "Region",
        .info = "Select the system region.",
        .info_categorized = "Select region.",
        .category_key = "system",
        .values = {
            { "auto", "Auto" },
            { "pal", "PAL" },
            { "ntsc-u", "NTSC-U" },
            { NULL, NULL }
        },
        .default_value = "pal"
    },
    {
        .key = "genesis_plus_gx_overscan",
        .desc = "Borders",
        .desc_categorized = "Borders",
        .info = "Display overscan regions.",
        .info_categorized = "Display overscan regions.",
        .category_key = "video",
        .values = {
            { "disabled", "Disabled" },
            { "top/bottom", "Top/Bottom" },
            { NULL, NULL }
        },
        .default_value = "disabled"
    },
    {
        .key = "genesis_plus_gx_sound_output",
        .desc = "Sound Output",
        .desc_categorized = "Sound",
        .info = "Stereo or mono output.",
        .info_categorized = "Stereo or mono output.",
        .category_key = "system",
        .values = {
            { "stereo", "Stereo" },
            { "mono", "Mono" },
            { NULL, NULL }
        },
        .default_value = "stereo"
    },
    { .key = NULL }
};

static struct retro_core_option_v2_definition local_definitions[] = {
    {
        .key = "genesis_plus_gx_region_detect",
        .desc = "Регион системы",
        .desc_categorized = "Регион",
        .info = "Выбор региона системы.",
        .info_categorized = "Выбор региона.",
        .category_key = "system",
        .values = {
            { "auto", "Авто" },
            { "pal", "ПАЛ" },
            { "ntsc-u", "НТСЦ-У" },
            { NULL, NULL }
        },
        /* Per libretro contract, defaults are still taken from US table. */
        .default_value = "auto"
    },
    { .key = NULL }
};

static struct retro_core_options_v2 us_options = {
    us_categories,
    us_definitions
};

static struct retro_core_options_v2 local_options = {
    local_categories,
    local_definitions
};

static void test_intl_partial_definition_fallback(void)
{
    struct retro_core_options_v2_intl intl = {
        &us_options,
        &local_options
    };
    gx_libretro_core_options_adapter adapter;

    assert(gx_libretro_core_options_bind_intl(&adapter, &intl));
    assert(gx_libretro_core_options_count(&adapter) == 3U);

    assert(strcmp(gx_libretro_core_options_get_variable(
        &adapter, "genesis_plus_gx_region_detect"), "pal") == 0);
    assert(strcmp(gx_libretro_core_options_get_label(&adapter, 0U), "Регион") == 0);
    assert(strcmp(gx_libretro_core_options_get_value_label(&adapter, 0U), "ПАЛ") == 0);

    /* Local table omits these entries; their US definitions remain visible. */
    assert(strcmp(gx_libretro_core_options_get_label(&adapter, 1U), "Borders") == 0);
    assert(strcmp(gx_libretro_core_options_get_variable(
        &adapter, "genesis_plus_gx_overscan"), "disabled") == 0);
    assert(strcmp(gx_libretro_core_options_category_label(&adapter, "system"),
                  "Система") == 0);
    assert(strcmp(gx_libretro_core_options_category_label(&adapter, "video"),
                  "Video") == 0);
    assert(strcmp(gx_libretro_core_options_category_info(&adapter, "video"),
                  "Video options") == 0);
}

static void test_updates_reset_and_validation(void)
{
    gx_libretro_core_options_adapter adapter;

    assert(gx_libretro_core_options_bind(&adapter, &us_options));
    assert(!gx_libretro_core_options_take_update(&adapter));

    assert(gx_libretro_core_options_set_value(
        &adapter, "genesis_plus_gx_region_detect", "ntsc-u") == GX_CORE_SETTINGS_OK);
    assert(strcmp(gx_libretro_core_options_get_variable(
        &adapter, "genesis_plus_gx_region_detect"), "ntsc-u") == 0);
    assert(gx_libretro_core_options_take_update(&adapter));

    assert(gx_libretro_core_options_set_value(
        &adapter, "genesis_plus_gx_region_detect", "NTSC") ==
        GX_CORE_SETTINGS_INVALID_VALUE);
    assert(gx_libretro_core_options_set_value(
        &adapter, "not_a_real_option", "true") == GX_CORE_SETTINGS_NOT_FOUND);

    assert(gx_libretro_core_options_reset_category(&adapter, "system") ==
           GX_CORE_SETTINGS_OK);
    assert(strcmp(gx_libretro_core_options_get_variable(
        &adapter, "genesis_plus_gx_region_detect"), "pal") == 0);
    assert(strcmp(gx_libretro_core_options_get_variable(
        &adapter, "genesis_plus_gx_sound_output"), "stereo") == 0);
    assert(gx_libretro_core_options_take_update(&adapter));

    assert(gx_libretro_core_options_reset_all(&adapter) == GX_CORE_SETTINGS_OK);
    assert(strcmp(gx_libretro_core_options_get_variable(
        &adapter, "genesis_plus_gx_overscan"), "disabled") == 0);
}

static void test_override_round_trip_and_old_keys(void)
{
    gx_libretro_core_options_adapter saved;
    gx_libretro_core_options_adapter loaded;
    gx_core_setting_override overrides[8];
    const gx_core_setting_override old_config[] = {
        { "genesis_plus_gx_region_detect", "ntsc-u" },
        { "genesis_plus_gx_removed_option", "true" },
        { "genesis_plus_gx_sound_output", "invalid-mode" }
    };
    gx_core_settings_import_report report;
    bool truncated = false;
    size_t count;

    assert(gx_libretro_core_options_bind(&saved, &us_options));
    assert(gx_libretro_core_options_set_value(
        &saved, "genesis_plus_gx_region_detect", "ntsc-u") == GX_CORE_SETTINGS_OK);
    assert(gx_libretro_core_options_set_value(
        &saved, "genesis_plus_gx_sound_output", "mono") == GX_CORE_SETTINGS_OK);

    count = gx_libretro_core_options_export_overrides(
        &saved, overrides, 8U, &truncated);
    assert(count == 2U);
    assert(!truncated);
    assert(strcmp(overrides[0].key, "genesis_plus_gx_region_detect") == 0);
    assert(strcmp(overrides[0].value, "ntsc-u") == 0);

    assert(gx_libretro_core_options_bind(&loaded, &us_options));
    assert(gx_libretro_core_options_import_overrides(
        &loaded, old_config, 3U, &report) == GX_CORE_SETTINGS_OK);
    assert(report.applied == 1U);
    assert(report.unknown_keys == 1U);
    assert(report.invalid_values == 1U);
    assert(strcmp(gx_libretro_core_options_get_variable(
        &loaded, "genesis_plus_gx_region_detect"), "ntsc-u") == 0);
    assert(gx_libretro_core_options_take_update(&loaded));
}

static void test_invalid_tables(void)
{
    gx_libretro_core_options_adapter adapter;
    struct retro_core_options_v2_intl invalid = {
        NULL,
        &local_options
    };

    assert(!gx_libretro_core_options_bind(NULL, &us_options));
    assert(!gx_libretro_core_options_bind(&adapter, NULL));
    assert(!gx_libretro_core_options_bind_intl(&adapter, &invalid));
}

int main(void)
{
    test_intl_partial_definition_fallback();
    test_updates_reset_and_validation();
    test_override_round_trip_and_old_keys();
    test_invalid_tables();
    puts("PASS: libretro Core Options V2 adapter tests");
    return 0;
}
