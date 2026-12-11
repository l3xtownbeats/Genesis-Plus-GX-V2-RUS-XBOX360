#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <libretro.h>
#include "libretro_host.h"

static retro_environment_t g_environment;
static retro_video_refresh_t g_video_refresh;
static retro_audio_sample_t g_audio_sample;
static retro_audio_sample_batch_t g_audio_batch;
static retro_input_poll_t g_input_poll;
static retro_input_state_t g_input_state;
static retro_log_printf_t g_log;

static unsigned g_init_calls;
static unsigned g_deinit_calls;
static unsigned g_load_calls;
static unsigned g_unload_calls;
static unsigned g_run_calls;
static unsigned g_video_calls;
static unsigned g_audio_calls;
static unsigned g_message_calls;
static unsigned g_log_calls;
static unsigned g_av_change_calls;
static int16_t g_p1_b;
static int16_t g_p2_a;
static int16_t g_p1_axis_x;
static enum retro_pixel_format g_video_format;
static const char *g_system_directory;
static const char *g_save_directory;
static char g_loaded_path[256];

static INPUT_STATE g_pads[2];
static uint32_t g_pad_status[2];
static unsigned g_xam_calls[2];

static uint16_t g_pixels[320U * 224U];
static const int16_t g_audio_samples[4] = { 100, -100, 200, -200 };

static struct retro_core_option_v2_category g_test_categories[] = {
    { "system", "System", "System options" },
    { "audio", "Audio", "Audio options" },
    { NULL, NULL, NULL }
};

static struct retro_core_option_v2_definition g_test_definitions[] = {
    {
        .key = "genesis_plus_gx_region_detect",
        .desc = "System Region",
        .desc_categorized = "Region",
        .info = "Select the system region.",
        .info_categorized = "Select region.",
        .category_key = "system",
        .values = {
            { "auto", "Auto" },
            { "ntsc-u", "NTSC-U" },
            { "pal", "PAL" },
            { NULL, NULL }
        },
        .default_value = "auto"
    },
    {
        .key = "genesis_plus_gx_sound_output",
        .desc = "Sound Output",
        .desc_categorized = "Output",
        .info = "Stereo or mono output.",
        .info_categorized = "Stereo or mono output.",
        .category_key = "audio",
        .values = {
            { "stereo", "Stereo" },
            { "mono", "Mono" },
            { NULL, NULL }
        },
        .default_value = "stereo"
    },
    { .key = NULL }
};

static struct retro_core_options_v2 g_test_options = {
    g_test_categories,
    g_test_definitions
};

uint32_t XamInputGetState(uint32_t user_index, uint32_t flags,
                          INPUT_STATE *state)
{
    if (user_index >= 2U || state == NULL)
        return ERROR_INVALID_PARAMETER;

    ++g_xam_calls[user_index];
    (void)flags;

    if (g_pad_status[user_index] != ERROR_SUCCESS)
        return g_pad_status[user_index];

    *state = g_pads[user_index];
    return ERROR_SUCCESS;
}

static void reset_observations(void)
{
    g_video_calls = 0U;
    g_audio_calls = 0U;
    g_message_calls = 0U;
    g_log_calls = 0U;
    g_av_change_calls = 0U;
    g_p1_b = 0;
    g_p2_a = 0;
    g_p1_axis_x = 0;
    g_xam_calls[0] = 0U;
    g_xam_calls[1] = 0U;
}

static void fake_set_environment(retro_environment_t callback)
{
    unsigned version = 0U;
    enum retro_pixel_format format = RETRO_PIXEL_FORMAT_RGB565;
    const char *directory = NULL;
    unsigned language = RETRO_LANGUAGE_ENGLISH;
    bool input_bitmasks = false;
    bool can_dupe = true;
    struct retro_log_callback log_callback;

    g_environment = callback;
    assert(g_environment != NULL);
    assert(g_environment(RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION, &version));
    assert(version >= 2U);
    assert(g_environment(RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2, &g_test_options));
    assert(g_environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format));
    assert(g_environment(RETRO_ENVIRONMENT_GET_CAN_DUPE, &can_dupe));
    assert(!can_dupe);
    {
        enum retro_pixel_format unsupported_format = RETRO_PIXEL_FORMAT_XRGB8888;
        assert(!g_environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT,
                              &unsupported_format));
    }
    assert(g_environment(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, &directory));
    g_system_directory = directory;
    assert(g_environment(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &directory));
    g_save_directory = directory;
    assert(g_environment(RETRO_ENVIRONMENT_GET_LANGUAGE, &language));
    assert(language == RETRO_LANGUAGE_ENGLISH);
    assert(g_environment(RETRO_ENVIRONMENT_GET_INPUT_BITMASKS, &input_bitmasks));
    assert(input_bitmasks);
    g_log = NULL;
    if (g_environment(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &log_callback)) {
        g_log = log_callback.log;
        assert(g_log != NULL);
    }
    g_video_format = format;
}

static void fake_set_video_refresh(retro_video_refresh_t callback)
{
    g_video_refresh = callback;
}

static void fake_set_audio_sample(retro_audio_sample_t callback)
{
    g_audio_sample = callback;
}

static void fake_set_audio_sample_batch(retro_audio_sample_batch_t callback)
{
    g_audio_batch = callback;
}

static void fake_set_input_poll(retro_input_poll_t callback)
{
    g_input_poll = callback;
}

static void fake_set_input_state(retro_input_state_t callback)
{
    g_input_state = callback;
}

static void fake_core_init(void)
{
    ++g_init_calls;
}

static void fake_core_deinit(void)
{
    ++g_deinit_calls;
}

static void fake_get_system_info(struct retro_system_info *info)
{
    memset(info, 0, sizeof(*info));
    info->library_name = "Genesis Plus GX";
    info->library_version = "pinned-test-core";
    info->valid_extensions =
        "m3u|mdx|md|smd|gen|bin|cue|iso|chd|bms|sms|gg|sg|68k|sgd";
    info->need_fullpath = true;
    info->block_extract = false;
}

static void fake_get_system_av_info(struct retro_system_av_info *info)
{
    memset(info, 0, sizeof(*info));
    info->geometry.base_width = 320U;
    info->geometry.base_height = 224U;
    info->geometry.max_width = 640U;
    info->geometry.max_height = 480U;
    info->geometry.aspect_ratio = 4.0F / 3.0F;
    info->timing.fps = 60.0;
    info->timing.sample_rate = 44100.0;
}

static bool fake_load_game(const struct retro_game_info *game)
{
    ++g_load_calls;
    assert(game != NULL);
    assert(game->path != NULL);
    assert(game->data == NULL);
    assert(game->size == 0U);
    (void)snprintf(g_loaded_path, sizeof(g_loaded_path), "%s", game->path);
    return true;
}

static void fake_unload_game(void)
{
    ++g_unload_calls;
}

static void fake_core_reset(void)
{
}

static void fake_core_run(void)
{
    ++g_run_calls;
    assert(g_input_poll != NULL);
    assert(g_input_state != NULL);

    /* Repeated libretro polls must reuse the snapshot prepared by the host. */
    g_input_poll();
    g_input_poll();

    g_p1_b = g_input_state(0U, RETRO_DEVICE_JOYPAD, 0U,
                           RETRO_DEVICE_ID_JOYPAD_B);
    g_p2_a = g_input_state(1U, RETRO_DEVICE_JOYPAD, 0U,
                           RETRO_DEVICE_ID_JOYPAD_A);
    g_p1_axis_x = g_input_state(0U, RETRO_DEVICE_ANALOG,
                                RETRO_DEVICE_INDEX_ANALOG_LEFT,
                                RETRO_DEVICE_ID_ANALOG_X);

    assert(g_video_refresh != NULL);
    g_video_refresh(g_pixels, 320U, 224U, 640U);

    assert(g_audio_sample != NULL);
    g_audio_sample(11, -11);
    assert(g_audio_batch != NULL);
    assert(g_audio_batch(g_audio_samples, 2U) == 2U);
}

static void fake_log_sink(enum retro_log_level level, const char *text)
{
    assert(level >= RETRO_LOG_DEBUG && level <= RETRO_LOG_ERROR);
    assert(text != NULL);
    ++g_log_calls;
}

static void test_video_sink(void *context, const void *data,
                            unsigned width, unsigned height, size_t pitch,
                            enum retro_pixel_format format)
{
    (void)context;
    assert(data == g_pixels);
    assert(width == 320U && height == 224U && pitch == 640U);
    assert(format == RETRO_PIXEL_FORMAT_RGB565);
    ++g_video_calls;
}

static size_t test_audio_sink(void *context, const int16_t *samples,
                              size_t frames, double sample_rate)
{
    (void)context;
    assert(samples != NULL);
    assert(frames > 0U);
    assert(sample_rate > 0.0);
    ++g_audio_calls;
    return frames;
}

static void test_message_sink(void *context, const char *text,
                              unsigned duration_frames)
{
    (void)context;
    assert(text != NULL);
    assert(duration_frames == 120U);
    ++g_message_calls;
}

static void test_log_sink(void *context, enum retro_log_level level,
                          const char *text)
{
    (void)context;
    fake_log_sink(level, text);
}

static void test_av_change_sink(void *context,
                                const struct retro_system_av_info *info)
{
    (void)context;
    assert(info != NULL);
    assert(info->geometry.base_width > 0U);
    ++g_av_change_calls;
}

static gx_libretro_core_api make_fake_core_api(void)
{
    gx_libretro_core_api api;
    memset(&api, 0, sizeof(api));
    api.set_environment = fake_set_environment;
    api.set_video_refresh = fake_set_video_refresh;
    api.set_audio_sample = fake_set_audio_sample;
    api.set_audio_sample_batch = fake_set_audio_sample_batch;
    api.set_input_poll = fake_set_input_poll;
    api.set_input_state = fake_set_input_state;
    api.init = fake_core_init;
    api.deinit = fake_core_deinit;
    api.get_system_info = fake_get_system_info;
    api.get_system_av_info = fake_get_system_av_info;
    api.load_game = fake_load_game;
    api.unload_game = fake_unload_game;
    api.run = fake_core_run;
    api.reset = fake_core_reset;
    return api;
}

static void reset_fake_core(void)
{
    g_environment = NULL;
    g_video_refresh = NULL;
    g_audio_sample = NULL;
    g_audio_batch = NULL;
    g_input_poll = NULL;
    g_input_state = NULL;
    g_log = NULL;
    g_init_calls = 0U;
    g_deinit_calls = 0U;
    g_load_calls = 0U;
    g_unload_calls = 0U;
    g_run_calls = 0U;
    g_system_directory = NULL;
    g_save_directory = NULL;
    g_pad_status[0] = ERROR_SUCCESS;
    g_pad_status[1] = ERROR_SUCCESS;
    memset(g_pads, 0, sizeof(g_pads));
    reset_observations();
}

static void test_host_callbacks_gameplay_and_options(void)
{
    gx_libretro_host host;
    gx_libretro_core_api api = make_fake_core_api();
    gx_libretro_host_io io;
    gx_quick_menu_event event = GX_QUICK_MENU_EVENT_NONE;
    struct retro_variable variable;
    bool variable_update = false;
    struct retro_message message = { "Test message", 120U };
    gx_core_setting_override overrides[8];
    bool truncated = false;
    size_t override_count;
    const gx_video_settings *video_settings;

    reset_fake_core();
    memset(&io, 0, sizeof(io));
    io.system_directory = "game:\\system";
    io.save_directory = "game:\\saves";
    io.language = RETRO_LANGUAGE_ENGLISH;
    io.video_frame = test_video_sink;
    io.audio_frames = test_audio_sink;
    io.message = test_message_sink;
    io.log_message = test_log_sink;
    io.av_info_changed = test_av_change_sink;

    assert(gx_libretro_host_init(&host, &api, &io) == GX_LIBRETRO_HOST_OK);
    assert(host.initialized);
    assert(g_init_calls == 1U);
    assert(host.options.ready);
    assert(strcmp(g_system_directory, "game:\\system") == 0);
    assert(strcmp(g_save_directory, "game:\\saves") == 0);
    assert(host.system_info.need_fullpath);
    assert(host.av_info.geometry.base_width == 320U);
    assert(host.pixel_format == RETRO_PIXEL_FORMAT_RGB565);

    /* In-game video settings are live host state, separate from the core. */
    video_settings = gx_libretro_host_get_video_settings(&host);
    assert(video_settings != NULL);
    assert(video_settings->aspect == GX_VIDEO_ASPECT_4_3);
    assert(!video_settings->smoothing_enabled);
    assert(gx_video_settings_get_sampler_filter(video_settings) ==
           GX_VIDEO_SAMPLER_POINT);
    assert(gx_libretro_host_set_video_aspect(
        &host, GX_VIDEO_ASPECT_16_9));
    assert(gx_libretro_host_set_video_smoothing(&host, true));
    video_settings = gx_libretro_host_get_video_settings(&host);
    assert(video_settings->aspect == GX_VIDEO_ASPECT_16_9);
    assert(video_settings->smoothing_enabled);
    assert(gx_video_settings_get_sampler_filter(video_settings) ==
           GX_VIDEO_SAMPLER_LINEAR);
    assert(gx_libretro_host_set_video_smoothing(&host, false));
    assert(gx_libretro_host_set_video_aspect(&host, GX_VIDEO_ASPECT_4_3));

    g_log(RETRO_LOG_INFO, "host test log %u", 7U);
    assert(g_log_calls == 1U);

    assert(g_environment(RETRO_ENVIRONMENT_SET_MESSAGE, &message));
    assert(g_message_calls == 1U);

    assert(gx_libretro_host_get_option(
        &host, "genesis_plus_gx_region_detect") != NULL);
    assert(strcmp(gx_libretro_host_get_option(
        &host, "genesis_plus_gx_region_detect"), "auto") == 0);

    assert(gx_libretro_host_set_option(
        &host, "genesis_plus_gx_region_detect", "pal") == GX_CORE_SETTINGS_OK);
    variable.key = "genesis_plus_gx_region_detect";
    variable.value = NULL;
    assert(g_environment(RETRO_ENVIRONMENT_GET_VARIABLE, &variable));
    assert(strcmp(variable.value, "pal") == 0);
    assert(g_environment(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &variable_update));
    assert(variable_update);
    override_count = gx_libretro_host_export_option_overrides(
        &host, overrides, 8U, &truncated);
    assert(override_count == 1U);
    assert(!truncated);
    assert(strcmp(overrides[0].key, "genesis_plus_gx_region_detect") == 0);
    assert(strcmp(overrides[0].value, "pal") == 0);

    assert(gx_libretro_host_load_game(&host, "game:\\Roms\\unsupported.zip") ==
           GX_LIBRETRO_HOST_UNSUPPORTED_CONTENT);
    assert(g_load_calls == 0U);
    assert(gx_libretro_host_load_game(&host, "game:\\Roms\\Sonic.bin") ==
           GX_LIBRETRO_HOST_OK);
    assert(g_load_calls == 1U);
    assert(gx_libretro_host_is_loaded(&host));
    assert(strcmp(g_loaded_path, "game:\\Roms\\Sonic.bin") == 0);
    assert(gx_libretro_host_load_game(&host, "game:\\Roms\\Other.bin") ==
           GX_LIBRETRO_HOST_ALREADY_LOADED);

    /* P1 Xbox A maps to Genesis B; P2 Xbox B maps to Genesis A. */
    g_pads[0].gamepad.buttons = INPUT_GAMEPAD_A;
    g_pads[0].gamepad.thumb_lx = 2345;
    g_pads[1].gamepad.buttons = INPUT_GAMEPAD_B;

    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_OK);
    assert(event == GX_QUICK_MENU_EVENT_NONE);
    assert(g_run_calls == 1U);
    assert(g_p1_b == 1);
    assert(g_p2_a == 1);
    assert(g_p1_axis_x == 2345);
    assert(g_xam_calls[0] == 1U);
    assert(g_xam_calls[1] == 1U);
    assert(g_video_calls == 1U);
    assert(g_audio_calls == 2U);
    assert(g_video_format == RETRO_PIXEL_FORMAT_RGB565);

    /* Runtime geometry change is forwarded to the AV sink. */
    {
        struct retro_game_geometry geometry = {
            256U, 224U, 640U, 480U, 4.0F / 3.0F
        };
        assert(g_environment(RETRO_ENVIRONMENT_SET_GEOMETRY, &geometry));
        assert(g_av_change_calls == 2U);
        assert(host.av_info.geometry.base_width == 256U);
        /* The AV sink is notified only after the current core call returns. */
        assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_OK);
        assert(g_av_change_calls == 3U);
    }

    assert(gx_libretro_host_reset(&host) == GX_LIBRETRO_HOST_OK);
    gx_libretro_host_deinit(&host);
    assert(g_unload_calls == 1U);
    assert(g_deinit_calls == 1U);
    assert(!gx_libretro_host_is_loaded(&host));
}

static void test_hotkey_pause_does_not_run_core_until_release(void)
{
    gx_libretro_host host;
    gx_libretro_core_api api = make_fake_core_api();
    gx_libretro_host_io io;
    gx_quick_menu_event event = GX_QUICK_MENU_EVENT_NONE;
    unsigned run_before;
    unsigned calls_before;

    reset_fake_core();
    memset(&io, 0, sizeof(io));
    io.system_directory = "game:\\system";
    io.save_directory = "game:\\saves";
    io.video_frame = test_video_sink;
    io.audio_frames = test_audio_sink;

    assert(gx_libretro_host_init(&host, &api, &io) == GX_LIBRETRO_HOST_OK);
    assert(gx_libretro_host_load_game(&host, "game:\\Roms\\Test.bin") ==
           GX_LIBRETRO_HOST_OK);
    run_before = g_run_calls;

    g_pads[0].gamepad.buttons =
        INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB;
    calls_before = g_xam_calls[0];
    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_PAUSED);
    assert(event == GX_QUICK_MENU_EVENT_OPENED);
    assert(gx_libretro_host_quick_menu_open(&host));
    assert(gx_libretro_host_core_input_blocked(&host));
    assert(g_run_calls == run_before);
    assert(g_xam_calls[0] == calls_before + 1U);

    /* A held chord never toggles repeatedly and does not advance the core. */
    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_PAUSED);
    assert(event == GX_QUICK_MENU_EVENT_NONE);
    assert(gx_libretro_host_quick_menu_open(&host));
    assert(g_run_calls == run_before);

    /* Partial release and re-press are not enough to re-arm the hotkey. */
    g_pads[0].gamepad.buttons = INPUT_GAMEPAD_RIGHT_THUMB;
    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_PAUSED);
    assert(event == GX_QUICK_MENU_EVENT_NONE);
    g_pads[0].gamepad.buttons =
        INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB;
    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_PAUSED);
    assert(event == GX_QUICK_MENU_EVENT_NONE);
    assert(gx_libretro_host_quick_menu_open(&host));

    /* Full release re-arms, but the open overlay still pauses the core. */
    g_pads[0].gamepad.buttons = 0U;
    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_PAUSED);
    assert(gx_libretro_host_quick_menu_open(&host));
    assert(gx_libretro_host_core_input_blocked(&host));
    assert(g_run_calls == run_before);

    /* A new full chord closes immediately; the held chord is still consumed. */
    g_pads[0].gamepad.buttons =
        INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB;
    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_PAUSED);
    assert(event == GX_QUICK_MENU_EVENT_CLOSED);
    assert(!gx_libretro_host_quick_menu_open(&host));
    assert(gx_libretro_host_core_input_blocked(&host));
    assert(g_run_calls == run_before);

    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_PAUSED);
    assert(event == GX_QUICK_MENU_EVENT_NONE);
    assert(gx_libretro_host_core_input_blocked(&host));
    assert(g_run_calls == run_before);

    /* Once released, the very next frame is permitted to reach retro_run. */
    g_pads[0].gamepad.buttons = 0U;
    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_OK);
    assert(event == GX_QUICK_MENU_EVENT_NONE);
    assert(!gx_libretro_host_core_input_blocked(&host));
    assert(g_run_calls == run_before + 1U);

    gx_libretro_host_deinit(&host);
}

static void test_player_two_chord_does_not_open_system_menu(void)
{
    gx_libretro_host host;
    gx_libretro_core_api api = make_fake_core_api();
    gx_libretro_host_io io;
    gx_quick_menu_event event = GX_QUICK_MENU_EVENT_NONE;

    reset_fake_core();
    memset(&io, 0, sizeof(io));
    io.system_directory = "game:\\system";
    io.save_directory = "game:\\saves";
    io.video_frame = test_video_sink;
    io.audio_frames = test_audio_sink;

    assert(gx_libretro_host_init(&host, &api, &io) == GX_LIBRETRO_HOST_OK);
    assert(gx_libretro_host_load_game(&host, "game:\\Roms\\Test.bin") ==
           GX_LIBRETRO_HOST_OK);

    g_pads[1].gamepad.buttons =
        INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB;

    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_OK);
    assert(event == GX_QUICK_MENU_EVENT_NONE);
    assert(!gx_libretro_host_quick_menu_open(&host));
    assert(g_run_calls == 1U);

    gx_libretro_host_deinit(&host);
}

static void test_resume_action_consumes_held_controller_buttons(void)
{
    gx_libretro_host host;
    gx_libretro_core_api api = make_fake_core_api();
    gx_libretro_host_io io;
    gx_quick_menu_event event = GX_QUICK_MENU_EVENT_NONE;
    unsigned run_before;

    reset_fake_core();
    memset(&io, 0, sizeof(io));
    io.system_directory = "game:\\system";
    io.save_directory = "game:\\saves";
    io.video_frame = test_video_sink;
    io.audio_frames = test_audio_sink;

    assert(gx_libretro_host_init(&host, &api, &io) == GX_LIBRETRO_HOST_OK);
    assert(gx_libretro_host_load_game(&host, "game:\\Roms\\Test.bin") ==
           GX_LIBRETRO_HOST_OK);
    run_before = g_run_calls;

    g_pads[0].gamepad.buttons =
        INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB;
    assert(gx_libretro_host_poll_input(&host) == GX_QUICK_MENU_EVENT_OPENED);
    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_PAUSED);
    assert(g_run_calls == run_before);

    /* Release the chord, then select Resume while Xbox A is still down. */
    g_pads[0].gamepad.buttons = 0U;
    assert(gx_libretro_host_poll_input(&host) == GX_QUICK_MENU_EVENT_NONE);
    g_pads[0].gamepad.buttons = INPUT_GAMEPAD_A;
    assert(gx_libretro_host_poll_input(&host) == GX_QUICK_MENU_EVENT_NONE);
    assert(gx_libretro_host_resume_game(&host));
    assert(!gx_libretro_host_quick_menu_open(&host));
    assert(gx_libretro_host_core_input_blocked(&host));

    /* The button that activated Resume cannot become a game input. */
    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_PAUSED);
    assert(g_run_calls == run_before);
    assert(g_p1_b == 0);

    /* Once A is released, the very next frame may resume the core. */
    g_pads[0].gamepad.buttons = 0U;
    assert(gx_libretro_host_run_frame(&host, &event) == GX_LIBRETRO_HOST_OK);
    assert(g_run_calls == run_before + 1U);
    assert(g_p1_b == 0);

    gx_libretro_host_deinit(&host);
}

int main(void)
{
    test_host_callbacks_gameplay_and_options();
    test_hotkey_pause_does_not_run_core_until_release();
    test_resume_action_consumes_held_controller_buttons();
    test_player_two_chord_does_not_open_system_menu();
    puts("PASS: unified Libretro host bridge tests");
    return 0;
}
