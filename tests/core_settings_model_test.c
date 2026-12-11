#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "core_settings_model.h"

static const char *const region_values[] = { "auto", "ntsc-u", "pal", "ntsc-j" };
static const char *const overscan_values[] = { "disabled", "top/bottom", "left/right", "full" };
static const char *const sound_values[] = { "stereo", "mono" };
static const char *const frameskip_values[] = { "disabled", "auto", "manual" };

static const gx_core_setting_source options[] = {
    { "genesis_plus_gx_region_detect", "System Region", "Specify the system region.",
      "system", region_values, NULL, 4U, "auto" },
    { "genesis_plus_gx_overscan", "Borders", "Display overscan regions.",
      "video", overscan_values, NULL, 4U, "disabled" },
    { "genesis_plus_gx_sound_output", "Sound Output", "Stereo or mono.",
      "audio", sound_values, NULL, 2U, "stereo" },
    { "genesis_plus_gx_frameskip", "Frameskip", "Skip frames.",
      "video", frameskip_values, NULL, 3U, "disabled" }
};

static void test_defaults_lookup_and_categories(void)
{
    gx_core_settings_model model;
    gx_core_setting_state states[4];

    assert(gx_core_settings_init(&model, options, states, 4U) == GX_CORE_SETTINGS_OK);
    assert(strcmp(gx_core_settings_get_value(&model, "genesis_plus_gx_region_detect"), "auto") == 0);
    assert(strcmp(gx_core_settings_get_value(&model, "genesis_plus_gx_sound_output"), "stereo") == 0);
    assert(gx_core_settings_get_value(&model, "unknown_option") == NULL);
    assert(gx_core_settings_count_category(&model, "video") == 2U);
    assert(gx_core_settings_category_item(&model, "video", 0U) == 1U);
    assert(gx_core_settings_category_item(&model, "video", 1U) == 3U);
    assert(gx_core_settings_category_item(&model, "video", 2U) == SIZE_MAX);
    assert(gx_core_settings_get_source(&model, 4U) == NULL);
}

static void test_set_cycle_and_dirty_flag(void)
{
    gx_core_settings_model model;
    gx_core_setting_state states[4];

    assert(gx_core_settings_init(&model, options, states, 4U) == GX_CORE_SETTINGS_OK);
    assert(!gx_core_settings_take_values_changed(&model));

    assert(gx_core_settings_set_value(&model, "genesis_plus_gx_region_detect", "pal") ==
           GX_CORE_SETTINGS_OK);
    assert(strcmp(gx_core_settings_get_value(&model, "genesis_plus_gx_region_detect"), "pal") == 0);
    assert(gx_core_settings_take_values_changed(&model));

    assert(gx_core_settings_cycle(&model, 0U, 1) == GX_CORE_SETTINGS_OK);
    assert(strcmp(gx_core_settings_get_value(&model, "genesis_plus_gx_region_detect"), "ntsc-j") == 0);
    assert(gx_core_settings_cycle(&model, 0U, 1) == GX_CORE_SETTINGS_OK);
    assert(strcmp(gx_core_settings_get_value(&model, "genesis_plus_gx_region_detect"), "auto") == 0);
    assert(gx_core_settings_cycle(&model, 0U, -1) == GX_CORE_SETTINGS_OK);
    assert(strcmp(gx_core_settings_get_value(&model, "genesis_plus_gx_region_detect"), "ntsc-j") == 0);
    assert(gx_core_settings_take_values_changed(&model));
    assert(!gx_core_settings_take_values_changed(&model));
}

static void test_validation_and_reset(void)
{
    gx_core_settings_model model;
    gx_core_setting_state states[4];

    assert(gx_core_settings_init(&model, options, states, 4U) == GX_CORE_SETTINGS_OK);
    assert(gx_core_settings_set_value(&model, "genesis_plus_gx_region_detect", "NTSC") ==
           GX_CORE_SETTINGS_INVALID_VALUE);
    assert(gx_core_settings_set_value(&model, "not_a_setting", "auto") ==
           GX_CORE_SETTINGS_NOT_FOUND);
    assert(gx_core_settings_set_value(&model, NULL, "auto") ==
           GX_CORE_SETTINGS_INVALID_ARGUMENT);

    assert(gx_core_settings_set_value(&model, "genesis_plus_gx_overscan", "full") ==
           GX_CORE_SETTINGS_OK);
    assert(gx_core_settings_set_value(&model, "genesis_plus_gx_sound_output", "mono") ==
           GX_CORE_SETTINGS_OK);
    assert(gx_core_settings_reset_category(&model, "video") == GX_CORE_SETTINGS_OK);
    assert(strcmp(gx_core_settings_get_value(&model, "genesis_plus_gx_overscan"), "disabled") == 0);
    assert(strcmp(gx_core_settings_get_value(&model, "genesis_plus_gx_sound_output"), "mono") == 0);
    assert(gx_core_settings_reset_all(&model) == GX_CORE_SETTINGS_OK);
    assert(strcmp(gx_core_settings_get_value(&model, "genesis_plus_gx_sound_output"), "stereo") == 0);
}

static void test_invalid_definition_tables(void)
{
    gx_core_settings_model model;
    gx_core_setting_state states[2];
    static const char *const values[] = { "yes", "no" };
    static const gx_core_setting_source duplicate[] = {
        { "same", "one", NULL, "system", values, NULL, 2U, "yes" },
        { "same", "two", NULL, "system", values, NULL, 2U, "yes" }
    };
    static const gx_core_setting_source bad_default[] = {
        { "bad", "bad", NULL, "system", values, NULL, 2U, "maybe" }
    };

    assert(gx_core_settings_init(&model, duplicate, states, 2U) ==
           GX_CORE_SETTINGS_INVALID_VALUE);
    assert(gx_core_settings_init(&model, bad_default, states, 1U) ==
           GX_CORE_SETTINGS_INVALID_VALUE);
    assert(gx_core_settings_init(NULL, options, states, 4U) ==
           GX_CORE_SETTINGS_INVALID_ARGUMENT);
}

int main(void)
{
    test_defaults_lookup_and_categories();
    test_set_cycle_and_dirty_flag();
    test_validation_and_reset();
    test_invalid_definition_tables();
    puts("PASS: core settings model tests");
    return 0;
}
