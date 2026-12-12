#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "settings_menu.h"

static unsigned g_change_calls;

/* Link-time test stub; this model test never polls physical controllers. */
uint32_t XamInputGetState(uint32_t user_index, uint32_t flags,
                          INPUT_STATE *state)
{
    (void)user_index;
    (void)flags;
    if (state != NULL)
        memset(state, 0, sizeof(*state));
    return ERROR_INVALID_PARAMETER;
}

static void settings_changed(void *context)
{
    unsigned *count = (unsigned *)context;
    ++(*count);
}

static void bind_fake_core_options(gx_libretro_host *host)
{
    static const char *const video_values[] = { "auto", "4:3", "16:9" };
    static const char *const audio_values[] = { "stereo", "mono" };
    static const char *const system_values[] = { "auto", "pal", "ntsc-u" };

    gx_libretro_core_options_adapter *adapter = &host->options;

    memset(adapter, 0, sizeof(*adapter));

    adapter->sources[0].key = "fake_video_aspect";
    adapter->sources[0].label = "Core Aspect";
    adapter->sources[0].description = "Aspect selected by the fake core.";
    adapter->sources[0].category = "video";
    adapter->sources[0].values = video_values;
    adapter->sources[0].value_count = 3U;
    adapter->sources[0].default_value = "auto";

    adapter->sources[1].key = "fake_audio_output";
    adapter->sources[1].label = "Core Audio Output";
    adapter->sources[1].description = "Audio mode selected by the fake core.";
    adapter->sources[1].category = "audio";
    adapter->sources[1].values = audio_values;
    adapter->sources[1].value_count = 2U;
    adapter->sources[1].default_value = "stereo";

    adapter->sources[2].key = "genesis_plus_gx_region_detect";
    adapter->sources[2].label = "System Region";
    adapter->sources[2].description = "System region selected by the fake core.";
    adapter->sources[2].category = "system";
    adapter->sources[2].values = system_values;
    adapter->sources[2].value_count = 3U;
    adapter->sources[2].default_value = "auto";

    adapter->states[0].selected_value = 0U;
    adapter->states[1].selected_value = 0U;
    adapter->states[2].selected_value = 0U;

    adapter->option_count = 3U;
    adapter->model.sources = adapter->sources;
    adapter->model.states = adapter->states;
    adapter->model.setting_count = 3U;
    adapter->ready = true;
}

static void init_menu(gx_settings_menu *menu, gx_libretro_host *host)
{
    gx_settings_menu_init(menu, host, settings_changed, &g_change_calls);
    assert(gx_settings_menu_show(menu));
}

static void test_root_categories_match_full_settings_tree(void)
{
    gx_libretro_host host;
    gx_settings_menu menu;
    gx_settings_menu_item_view item;
    size_t i;

    memset(&host, 0, sizeof(host));
    host.initialized = true;
    gx_video_settings_init(&host.video_settings);
    g_change_calls = 0U;

    init_menu(&menu, &host);
    assert(gx_settings_menu_is_open(&menu));
    assert(gx_settings_menu_current_page(&menu) == GX_SETTINGS_PAGE_ROOT);
    assert(strcmp(gx_settings_menu_page_title(
        gx_settings_menu_current_page(&menu)), "Настройки") == 0);
    assert(gx_settings_menu_item_count(&menu) == 8U);

    for (i = 0U; i < 8U; ++i) {
        assert(gx_settings_menu_get_item(&menu, i, &item));
        assert(item.kind == GX_SETTINGS_ITEM_SUBMENU);
        assert(item.enabled);
    }
    assert(strcmp(item.label, "Стиль меню") == 0);
    assert(gx_settings_menu_handle_input(
        &menu, GX_SETTINGS_INPUT_CONFIRM) == GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_current_page(&menu) == GX_SETTINGS_PAGE_DISPLAY);
    assert(strcmp(gx_settings_menu_page_title(GX_SETTINGS_PAGE_DISPLAY), "Экран") == 0);
    assert(gx_settings_menu_depth(&menu) == 2U);
}

static void test_display_choice_updates_live_video_settings(void)
{
    gx_libretro_host host;
    gx_settings_menu menu;
    gx_settings_menu_item_view item;
    gx_video_viewport viewport;

    memset(&host, 0, sizeof(host));
    host.initialized = true;
    gx_video_settings_init(&host.video_settings);
    g_change_calls = 0U;

    init_menu(&menu, &host);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_get_item(&menu, 0U, &item));
    assert(item.kind == GX_SETTINGS_ITEM_CHOICE);
    assert(strcmp(item.id, "display.aspect") == 0);
    assert(strcmp(item.label, "Соотношение сторон") == 0);
    assert(item.value == GX_VIDEO_ASPECT_4_3);
    assert(item.choice_count == 2U);

    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_RIGHT) ==
           GX_SETTINGS_MENU_VALUE_CHANGED);
    assert(host.video_settings.aspect == GX_VIDEO_ASPECT_16_9);
    assert(g_change_calls == 1U);
    assert(gx_video_settings_compute_viewport(
        &host.video_settings, 1280U, 720U, &viewport));
    assert(viewport.x == 0U && viewport.width == 1280U);
    assert(gx_settings_menu_take_values_changed(&menu));
    assert(!gx_settings_menu_take_values_changed(&menu));

    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_LEFT) ==
           GX_SETTINGS_MENU_VALUE_CHANGED);
    assert(host.video_settings.aspect == GX_VIDEO_ASPECT_4_3);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_BACK) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_current_page(&menu) == GX_SETTINGS_PAGE_ROOT);
}

static void test_graphics_toggle_changes_point_linear_and_quality_label(void)
{
    gx_libretro_host host;
    gx_settings_menu menu;
    gx_settings_menu_item_view smoothing;
    gx_settings_menu_item_view quality;

    memset(&host, 0, sizeof(host));
    host.initialized = true;
    gx_video_settings_init(&host.video_settings);
    g_change_calls = 0U;

    init_menu(&menu, &host);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
           GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_current_page(&menu) == GX_SETTINGS_PAGE_GRAPHICS);

    assert(gx_settings_menu_get_item(&menu, 0U, &smoothing));
    assert(smoothing.kind == GX_SETTINGS_ITEM_TOGGLE);
    assert(strcmp(smoothing.label, "Сглаживание резервного режима") == 0);
    assert(smoothing.value == 0);
    assert(strstr(smoothing.value_text, "ВЫКЛ") != NULL);
    assert(gx_settings_menu_get_item(&menu, 1U, &quality));
    assert(quality.kind == GX_SETTINGS_ITEM_CHOICE);
    assert(strcmp(quality.id, "graphics.shader_profile") == 0);
    assert(quality.value == GX_VIDEO_SHADER_SHARP_BILINEAR);
    assert(quality.choice_count == GX_VIDEO_SHADER_PROFILE_COUNT);
    assert(strstr(quality.value_text, "РЕКОМЕНДУЕТСЯ") != NULL);

    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_VALUE_CHANGED);
    assert(host.video_settings.smoothing_enabled);
    assert(gx_video_settings_get_sampler_filter(&host.video_settings) ==
           GX_VIDEO_SAMPLER_LINEAR);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
           GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_get_item(&menu, 2U, &quality));
    assert(quality.kind == GX_SETTINGS_ITEM_LABEL);
    assert(strstr(quality.value_text, "Sharp Bilinear") != NULL);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_RIGHT) ==
           GX_SETTINGS_MENU_VALUE_CHANGED);
    assert(host.video_settings.shader_profile == GX_VIDEO_SHADER_BILINEAR);
    assert(gx_settings_menu_get_item(&menu, 1U, &quality));
    assert(strstr(quality.value_text, "Bilinear") != NULL);
}

static void test_core_options_are_inserted_into_matching_categories(void)
{
    gx_libretro_host host;
    gx_settings_menu menu;
    gx_settings_menu_item_view item;

    memset(&host, 0, sizeof(host));
    host.initialized = true;
    gx_video_settings_init(&host.video_settings);
    bind_fake_core_options(&host);
    g_change_calls = 0U;
    init_menu(&menu, &host);

    /* Core category "video" belongs to Graphics, not the 4:3/16:9 Display page. */
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
           GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_current_page(&menu) == GX_SETTINGS_PAGE_GRAPHICS);
    assert(gx_settings_menu_item_count(&menu) == 4U);
    assert(gx_settings_menu_get_item(&menu, 3U, &item));
    assert(item.from_core);
    assert(strcmp(item.id, "fake_video_aspect") == 0);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
           GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
           GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_selected_index(&menu) == 3U);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_RIGHT) ==
           GX_SETTINGS_MENU_VALUE_CHANGED);
    assert(host.options.states[0].selected_value == 1U);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_LEFT) ==
           GX_SETTINGS_MENU_VALUE_CHANGED);
    assert(host.options.states[0].selected_value == 0U);

    /* Open Audio page: one static helper row plus the core's audio choices. */
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_BACK) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    init_menu(&menu, &host);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
           GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
           GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
           GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_current_page(&menu) == GX_SETTINGS_PAGE_AUDIO);
    assert(gx_settings_menu_item_count(&menu) == 2U);
    assert(gx_settings_menu_get_item(&menu, 1U, &item));
    assert(item.from_core);
    assert(strcmp(item.id, "fake_audio_output") == 0);
    assert(item.choice_count == 2U);
    /* The only selectable row is auto-selected after entering the page. */
    assert(gx_settings_menu_selected_index(&menu) == 1U);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_RIGHT) ==
           GX_SETTINGS_MENU_VALUE_CHANGED);
    assert(host.options.states[1].selected_value == 1U);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_LEFT) ==
           GX_SETTINGS_MENU_VALUE_CHANGED);
    assert(host.options.states[1].selected_value == 0U);

    /* Game & Saves page contains core system options. */
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_BACK) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    for (int i = 0; i < 2; ++i)
        assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
               GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_current_page(&menu) == GX_SETTINGS_PAGE_GAME_SAVES);
    assert(gx_settings_menu_item_count(&menu) == 2U);
    assert(gx_settings_menu_get_item(&menu, 1U, &item));
    assert(item.from_core);
    assert(strcmp(item.id, "genesis_plus_gx_region_detect") == 0);
    assert(strcmp(item.label, "Регион системы") == 0);
    assert(strcmp(item.value_text, "Авто") == 0);
}

static void test_controls_deadzone_slider_updates_live_input(void)
{
    gx_libretro_host host;
    gx_settings_menu menu;
    gx_settings_menu_item_view item;
    int i;

    memset(&host, 0, sizeof(host));
    host.initialized = true;
    gx_video_settings_init(&host.video_settings);
    g_change_calls = 0U;
    init_menu(&menu, &host);

    for (i = 0; i < 4; ++i)
        assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
               GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_current_page(&menu) == GX_SETTINGS_PAGE_CONTROLS);

    assert(gx_settings_menu_selected_index(&menu) == 2U);
    assert(gx_settings_menu_get_item(&menu, 2U, &item));
    assert(item.kind == GX_SETTINGS_ITEM_SLIDER);
    assert(strcmp(item.id, "controls.deadzone") == 0);
    assert(strcmp(item.label, "Мёртвая зона стиков") == 0);
    assert(item.minimum == 0 && item.maximum == 50 && item.step == 5);
    assert(strcmp(item.suffix, "%") == 0);
    assert(item.value == 0);

    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_RIGHT) ==
           GX_SETTINGS_MENU_VALUE_CHANGED);
    assert(gx_libretro_host_get_stick_deadzone(&host) == 5U);
    assert(gx_settings_menu_get_item(&menu, 2U, &item));
    assert(item.value == 5);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_LEFT) ==
           GX_SETTINGS_MENU_VALUE_CHANGED);
    assert(gx_libretro_host_get_stick_deadzone(&host) == 0U);
    assert(g_change_calls == 2U);
}

static void test_system_actions_restore_defaults(void)
{
    gx_libretro_host host;
    gx_settings_menu menu;

    memset(&host, 0, sizeof(host));
    host.initialized = true;
    gx_video_settings_init(&host.video_settings);
    bind_fake_core_options(&host);
    assert(gx_video_settings_set_aspect(
        &host.video_settings, GX_VIDEO_ASPECT_16_9));
    assert(gx_video_settings_set_smoothing(&host.video_settings, true));
    assert(gx_video_settings_set_shader_profile(
        &host.video_settings, GX_VIDEO_SHADER_CRT));
    host.options.states[1].selected_value = 1U;
    g_change_calls = 0U;

    init_menu(&menu, &host);
    for (int i = 0; i < 6; ++i)
        assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
               GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_current_page(&menu) == GX_SETTINGS_PAGE_SYSTEM);
    assert(gx_settings_menu_item_count(&menu) == 3U);

    /* Destructive reset first opens a confirmation dialog; state is unchanged. */
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_CONFIRMATION_REQUIRED);
    assert(gx_settings_menu_confirmation_pending(&menu));
    assert(strcmp(gx_settings_menu_confirmation_title(&menu),
                  "Сбросить настройки изображения?") == 0);
    assert(gx_settings_menu_confirmation_message(&menu) != NULL);
    assert(host.video_settings.aspect == GX_VIDEO_ASPECT_16_9);
    assert(host.video_settings.smoothing_enabled);

    /* B cancels without changing values or setting the dirty flag. */
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_BACK) ==
           GX_SETTINGS_MENU_ACTION_CANCELLED);
    assert(!gx_settings_menu_confirmation_pending(&menu));
    assert(host.video_settings.aspect == GX_VIDEO_ASPECT_16_9);
    assert(host.video_settings.smoothing_enabled);
    assert(!gx_settings_menu_take_values_changed(&menu));

    /* Confirm the video reset explicitly. */
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_CONFIRMATION_REQUIRED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_ACTION_COMPLETED);
    assert(!gx_settings_menu_confirmation_pending(&menu));
    assert(host.video_settings.aspect == GX_VIDEO_ASPECT_4_3);
    assert(!host.video_settings.smoothing_enabled);
    assert(host.video_settings.shader_profile == GX_VIDEO_SHADER_SHARP_BILINEAR);
    assert(gx_settings_menu_take_values_changed(&menu));

    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
           GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_CONFIRMATION_REQUIRED);
    assert(gx_settings_menu_confirmation_pending(&menu));
    assert(strcmp(gx_settings_menu_confirmation_title(&menu),
                  "Сбросить параметры ядра?") == 0);
    assert(host.options.states[1].selected_value == 1U);

    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_ACTION_COMPLETED);
    assert(!gx_settings_menu_confirmation_pending(&menu));
    assert(host.options.states[1].selected_value == 0U);
    assert(host.options.states[2].selected_value == 0U);
    assert(gx_settings_menu_take_values_changed(&menu));
}

static void test_reopening_settings_cancels_stale_confirmation(void)
{
    gx_libretro_host host;
    gx_settings_menu menu;
    int i;

    memset(&host, 0, sizeof(host));
    host.initialized = true;
    gx_video_settings_init(&host.video_settings);
    assert(gx_video_settings_set_aspect(&host.video_settings,
                                        GX_VIDEO_ASPECT_16_9));
    assert(gx_video_settings_set_smoothing(&host.video_settings, true));
    init_menu(&menu, &host);

    for (i = 0; i < 6; ++i)
        assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
               GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_current_page(&menu) == GX_SETTINGS_PAGE_SYSTEM);

    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_CONFIRMATION_REQUIRED);
    assert(gx_settings_menu_confirmation_pending(&menu));
    assert(host.video_settings.aspect == GX_VIDEO_ASPECT_16_9);
    assert(host.video_settings.smoothing_enabled);

    assert(gx_settings_menu_show(&menu));
    assert(gx_settings_menu_current_page(&menu) == GX_SETTINGS_PAGE_ROOT);
    assert(!gx_settings_menu_confirmation_pending(&menu));
    assert(host.video_settings.aspect == GX_VIDEO_ASPECT_16_9);
    assert(host.video_settings.smoothing_enabled);
}

static void test_back_at_root_closes_menu_and_unavailable_host_disables_values(void)
{
    gx_settings_menu menu;
    gx_settings_menu_item_view item;

    gx_settings_menu_init(&menu, NULL, NULL, NULL);
    assert(gx_settings_menu_show(&menu));
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_get_item(&menu, 0U, &item));
    assert(!item.enabled);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_BACK) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_BACK) ==
           GX_SETTINGS_MENU_CLOSED);
    assert(!gx_settings_menu_is_open(&menu));
}

static void test_menu_style_choices_update_live_frontend_preferences(void)
{
    gx_libretro_host host;
    gx_settings_menu menu;
    gx_settings_menu_item_view item;

    memset(&host, 0, sizeof(host));
    host.initialized = true;
    gx_video_settings_init(&host.video_settings);
    g_change_calls = 0U;
    init_menu(&menu, &host);

    for (unsigned i = 0U; i < 7U; ++i)
        assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
               GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_CONFIRM) ==
           GX_SETTINGS_MENU_PAGE_CHANGED);
    assert(gx_settings_menu_current_page(&menu) == GX_SETTINGS_PAGE_MENU_STYLE);
    assert(gx_settings_menu_item_count(&menu) == 2U);
    assert(gx_settings_menu_get_item(&menu, 0U, &item));
    assert(strcmp(item.id, "menu.theme") == 0);
    assert(item.value == 0);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_RIGHT) ==
           GX_SETTINGS_MENU_VALUE_CHANGED);
    assert(host.ui_theme == 1U);
    assert(g_change_calls == 1U);
    assert(gx_settings_menu_get_item(&menu, 1U, &item));
    assert(strcmp(item.id, "menu.scale") == 0);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_DOWN) ==
           GX_SETTINGS_MENU_SELECTION_CHANGED);
    assert(gx_settings_menu_handle_input(&menu, GX_SETTINGS_INPUT_RIGHT) ==
           GX_SETTINGS_MENU_VALUE_CHANGED);
    assert(host.ui_scale == 1U);
}

int main(void)
{
    test_root_categories_match_full_settings_tree();
    test_menu_style_choices_update_live_frontend_preferences();
    test_display_choice_updates_live_video_settings();
    test_graphics_toggle_changes_point_linear_and_quality_label();
    test_core_options_are_inserted_into_matching_categories();
    test_controls_deadzone_slider_updates_live_input();
    test_system_actions_restore_defaults();
    test_reopening_settings_cancels_stale_confirmation();
    test_back_at_root_closes_menu_and_unavailable_host_disables_values();
    puts("PASS: SMAS-style settings menu model tests");
    return 0;
}
