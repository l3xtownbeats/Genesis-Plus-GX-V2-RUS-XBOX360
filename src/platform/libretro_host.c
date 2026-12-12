#include "libretro_host.h"

#include "rom_extension_filter.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static bool gx_libretro_host_environment(unsigned command, void *data);
static void gx_libretro_host_video_refresh(const void *data,
                                           unsigned width,
                                           unsigned height,
                                           size_t pitch);
static void gx_libretro_host_audio_sample(int16_t left, int16_t right);
static size_t gx_libretro_host_audio_batch(const int16_t *samples,
                                           size_t frames);
static void gx_libretro_host_input_poll(void);
static int16_t gx_libretro_host_input_state(unsigned port,
                                            unsigned device,
                                            unsigned index,
                                            unsigned id);
static void gx_libretro_host_log(enum retro_log_level level,
                                 const char *format, ...);

static gx_libretro_host *gx_active_host;

static void gx_libretro_host_notify_av_info(gx_libretro_host *host)
{
    if (host == NULL || !host->av_info_notification_pending)
        return;

    host->av_info_notification_pending = false;
    if (host->io.av_info_changed != NULL)
        host->io.av_info_changed(host->io.context, &host->av_info);
}

static bool gx_core_api_valid(const gx_libretro_core_api *core)
{
    return core != NULL &&
           core->set_environment != NULL &&
           core->set_video_refresh != NULL &&
           core->set_audio_sample != NULL &&
           core->set_audio_sample_batch != NULL &&
           core->set_input_poll != NULL &&
           core->set_input_state != NULL &&
           core->init != NULL &&
           core->deinit != NULL &&
           core->get_system_info != NULL &&
           core->get_system_av_info != NULL &&
           core->load_game != NULL &&
           core->unload_game != NULL &&
           core->run != NULL;
}

gx_libretro_host_status gx_libretro_host_init(
    gx_libretro_host *host,
    const gx_libretro_core_api *core,
    const gx_libretro_host_io *io)
{
    if (host == NULL || !gx_core_api_valid(core) || io == NULL ||
        io->video_frame == NULL || io->audio_frames == NULL)
        return GX_LIBRETRO_HOST_INVALID_ARGUMENT;

    if (gx_active_host != NULL && gx_active_host->initialized)
        return GX_LIBRETRO_HOST_CORE_FAILURE;

    memset(host, 0, sizeof(*host));
    host->core = *core;
    host->io = *io;
    if (host->io.supported_pixel_formats == 0U) {
        /* Conservative Xenos baseline; XRGB8888 must be explicitly opted in. */
        host->io.supported_pixel_formats =
            GX_LIBRETRO_PIXEL_FORMAT_BIT(RETRO_PIXEL_FORMAT_0RGB1555) |
            GX_LIBRETRO_PIXEL_FORMAT_BIT(RETRO_PIXEL_FORMAT_RGB565);
    }
    host->pixel_format = RETRO_PIXEL_FORMAT_0RGB1555;
    gx_xsdk_input_init(&host->input);
    gx_video_settings_init(&host->video_settings);
    host->ui_theme = 0U; /* NOIR / CHAMPAGNE */
    host->ui_scale = 0U; /* Standard */
    gx_active_host = host;

    host->core.set_environment(gx_libretro_host_environment);
    host->core.set_video_refresh(gx_libretro_host_video_refresh);
    host->core.set_audio_sample(gx_libretro_host_audio_sample);
    host->core.set_audio_sample_batch(gx_libretro_host_audio_batch);
    host->core.set_input_poll(gx_libretro_host_input_poll);
    host->core.set_input_state(gx_libretro_host_input_state);
    host->core.init();

    memset(&host->system_info, 0, sizeof(host->system_info));
    memset(&host->av_info, 0, sizeof(host->av_info));
    host->core.get_system_info(&host->system_info);
    host->core.get_system_av_info(&host->av_info);

    if (host->system_info.valid_extensions == NULL ||
        host->system_info.valid_extensions[0] == '\0') {
        host->core.deinit();
        host->initialized = false;
        gx_active_host = NULL;
        return GX_LIBRETRO_HOST_CORE_FAILURE;
    }

    host->initialized = true;
    host->av_info_notification_pending = true;
    gx_libretro_host_notify_av_info(host);
    return GX_LIBRETRO_HOST_OK;
}

gx_libretro_host_status gx_libretro_host_load_game(
    gx_libretro_host *host, const char *full_rom_path)
{
    struct retro_game_info game;

    if (host == NULL || !host->initialized)
        return GX_LIBRETRO_HOST_NOT_INITIALIZED;
    if (host->game_loaded)
        return GX_LIBRETRO_HOST_ALREADY_LOADED;
    if (full_rom_path == NULL || full_rom_path[0] == '\0')
        return GX_LIBRETRO_HOST_INVALID_ARGUMENT;
    if (!gx_rom_extension_is_supported(
            full_rom_path, host->system_info.valid_extensions))
        return GX_LIBRETRO_HOST_UNSUPPORTED_CONTENT;

    memset(&game, 0, sizeof(game));
    game.path = full_rom_path;

    /*
     * Genesis Plus GX reports need_fullpath=true. Keep data=NULL and pass the
     * actual path so the core's own file loading and format handling is used.
     */
    if (!host->system_info.need_fullpath)
        return GX_LIBRETRO_HOST_CORE_FAILURE;

    if (!host->core.load_game(&game))
        return GX_LIBRETRO_HOST_CORE_FAILURE;

    host->game_loaded = true;
    host->frame_input_sampled = false;
    host->frame_quick_menu_event = GX_QUICK_MENU_EVENT_NONE;
    host->core.get_system_av_info(&host->av_info);
    host->av_info_notification_pending = true;
    gx_libretro_host_notify_av_info(host);
    return GX_LIBRETRO_HOST_OK;
}

void gx_libretro_host_unload_game(gx_libretro_host *host)
{
    if (host == NULL || !host->initialized || !host->game_loaded)
        return;

    host->core.unload_game();
    host->game_loaded = false;
}

void gx_libretro_host_deinit(gx_libretro_host *host)
{
    if (host == NULL || !host->initialized)
        return;

    gx_libretro_host_unload_game(host);
    host->core.deinit();
    host->initialized = false;
    host->frame_active = false;
    host->frame_input_sampled = false;

    if (gx_active_host == host)
        gx_active_host = NULL;
}

gx_libretro_host_status gx_libretro_host_reset(gx_libretro_host *host)
{
    if (host == NULL || !host->initialized)
        return GX_LIBRETRO_HOST_NOT_INITIALIZED;
    if (!host->game_loaded)
        return GX_LIBRETRO_HOST_NO_GAME;
    if (host->core.reset == NULL)
        return GX_LIBRETRO_HOST_CORE_FAILURE;

    host->core.reset();
    gx_libretro_host_notify_av_info(host);
    return GX_LIBRETRO_HOST_OK;
}

static void gx_libretro_host_update_release_gates(gx_libretro_host *host)
{
    unsigned port;

    for (port = 0U; port < 2U; ++port) {
        gx_libretro_pad_state *state = &host->input.port[port];
        const uint16_t still_pressed =
            (uint16_t)(state->joypad_mask & host->release_gate_buttons[port]);

        host->release_gate_buttons[port] = still_pressed;
        state->joypad_mask = (uint16_t)(state->joypad_mask & ~still_pressed);

        if (host->release_gate_analog[port]) {
            const bool stick_active =
                state->analog[0][0] > 2048 || state->analog[0][0] < -2048 ||
                state->analog[0][1] > 2048 || state->analog[0][1] < -2048 ||
                state->analog[1][0] > 2048 || state->analog[1][0] < -2048 ||
                state->analog[1][1] > 2048 || state->analog[1][1] < -2048;

            if (!stick_active)
                host->release_gate_analog[port] = false;
            else {
                state->analog[0][0] = 0;
                state->analog[0][1] = 0;
                state->analog[1][0] = 0;
                state->analog[1][1] = 0;
            }
        }
    }
}

gx_quick_menu_event gx_libretro_host_poll_input(gx_libretro_host *host)
{
    if (host == NULL || !host->initialized)
        return GX_QUICK_MENU_EVENT_NONE;

    if (host->frame_input_sampled)
        return host->frame_quick_menu_event;

    if (host->game_loaded)
        host->frame_quick_menu_event = gx_xsdk_input_poll(&host->input);
    else {
        gx_xsdk_input_poll_frontend(&host->input);
        host->frame_quick_menu_event = GX_QUICK_MENU_EVENT_NONE;
    }
    gx_libretro_host_update_release_gates(host);
    host->frame_input_sampled = true;
    return host->frame_quick_menu_event;
}

bool gx_libretro_host_resume_game(gx_libretro_host *host)
{
    unsigned port;

    if (host == NULL || !host->initialized || !host->game_loaded ||
        !gx_xsdk_input_menu_open(&host->input))
        return false;

    gx_quick_menu_hotkey_close(&host->input.quick_menu);

    for (port = 0U; port < 2U; ++port) {
        const gx_libretro_pad_state *state = &host->input.port[port];
        host->release_gate_buttons[port] = state->joypad_mask;
        host->release_gate_analog[port] =
            state->analog[0][0] > 2048 || state->analog[0][0] < -2048 ||
            state->analog[0][1] > 2048 || state->analog[0][1] < -2048 ||
            state->analog[1][0] > 2048 || state->analog[1][0] < -2048 ||
            state->analog[1][1] > 2048 || state->analog[1][1] < -2048;
    }

    if (host->frame_input_sampled)
        gx_libretro_host_update_release_gates(host);

    /* A still-held L3+R3 chord remains independently gated by the hotkey state. */
    return true;
}

gx_libretro_host_status gx_libretro_host_run_frame(
    gx_libretro_host *host,
    gx_quick_menu_event *quick_menu_event)
{
    gx_quick_menu_event event;

    if (quick_menu_event != NULL)
        *quick_menu_event = GX_QUICK_MENU_EVENT_NONE;

    if (host == NULL || !host->initialized)
        return GX_LIBRETRO_HOST_NOT_INITIALIZED;
    if (!host->game_loaded)
        return GX_LIBRETRO_HOST_NO_GAME;

    event = gx_libretro_host_poll_input(host);
    if (quick_menu_event != NULL)
        *quick_menu_event = event;

    if (gx_xsdk_input_blocks_core(&host->input) ||
        host->release_gate_buttons[0] != 0U ||
        host->release_gate_buttons[1] != 0U ||
        host->release_gate_analog[0] ||
        host->release_gate_analog[1]) {
        host->frame_input_sampled = false;
        return GX_LIBRETRO_HOST_PAUSED;
    }

    host->frame_active = true;
    host->core.run();
    host->frame_active = false;
    host->frame_input_sampled = false;
    host->frame_quick_menu_event = GX_QUICK_MENU_EVENT_NONE;

    /* Geometry changes are applied after retro_run(), never inside its callback. */
    gx_libretro_host_notify_av_info(host);
    return GX_LIBRETRO_HOST_OK;
}

bool gx_libretro_host_is_loaded(const gx_libretro_host *host)
{
    return host != NULL && host->initialized && host->game_loaded;
}

bool gx_libretro_host_quick_menu_open(const gx_libretro_host *host)
{
    return host != NULL && gx_xsdk_input_menu_open(&host->input);
}

bool gx_libretro_host_core_input_blocked(const gx_libretro_host *host)
{
    return host != NULL &&
           (gx_xsdk_input_blocks_core(&host->input) ||
            host->release_gate_buttons[0] != 0U ||
            host->release_gate_buttons[1] != 0U ||
            host->release_gate_analog[0] ||
            host->release_gate_analog[1]);
}

const gx_libretro_core_options_adapter *gx_libretro_host_get_options(
    const gx_libretro_host *host)
{
    return host != NULL && host->options.ready ? &host->options : NULL;
}

const gx_xsdk_input *gx_libretro_host_get_input(const gx_libretro_host *host)
{
    return host != NULL ? &host->input : NULL;
}

const gx_video_settings *gx_libretro_host_get_video_settings(
    const gx_libretro_host *host)
{
    return host != NULL && host->initialized ? &host->video_settings : NULL;
}

bool gx_libretro_host_set_video_aspect(gx_libretro_host *host,
                                       gx_video_aspect_mode aspect)
{
    if (host == NULL || !host->initialized)
        return false;

    return gx_video_settings_set_aspect(&host->video_settings, aspect);
}

bool gx_libretro_host_set_video_smoothing(gx_libretro_host *host,
                                          bool enabled)
{
    if (host == NULL || !host->initialized)
        return false;

    return gx_video_settings_set_smoothing(&host->video_settings, enabled);
}

bool gx_libretro_host_set_video_shader_profile(
    gx_libretro_host *host, gx_video_shader_profile profile)
{
    if (host == NULL || !host->initialized)
        return false;

    return gx_video_settings_set_shader_profile(
        &host->video_settings, profile);
}

unsigned gx_libretro_host_get_stick_deadzone(const gx_libretro_host *host)
{
    return host != NULL && host->initialized
        ? gx_xsdk_input_get_deadzone(&host->input)
        : 0U;
}

bool gx_libretro_host_set_stick_deadzone(gx_libretro_host *host,
                                         unsigned percent)
{
    if (host == NULL || !host->initialized)
        return false;

    return gx_xsdk_input_set_deadzone(&host->input, percent);
}

static bool gx_libretro_host_environment(unsigned command, void *data)
{
    gx_libretro_host *host = gx_active_host;

    if (host == NULL || data == NULL)
        return false;

    switch (command) {
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
        *(unsigned *)data = 2U;
        return true;

    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
        return gx_libretro_core_options_bind(
            &host->options,
            (const struct retro_core_options_v2 *)data);

    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL:
        return gx_libretro_core_options_bind_intl(
            &host->options,
            (const struct retro_core_options_v2_intl *)data);

    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *variable = (struct retro_variable *)data;
        if (variable->key == NULL)
            return false;
        variable->value = gx_libretro_core_options_get_variable(
            &host->options, variable->key);
        return variable->value != NULL;
    }

    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *(bool *)data = gx_libretro_core_options_take_update(&host->options);
        return true;

    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        if (host->io.system_directory == NULL)
            return false;
        *(const char **)data = host->io.system_directory;
        return true;

    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        if (host->io.save_directory == NULL)
            return false;
        *(const char **)data = host->io.save_directory;
        return true;

    case RETRO_ENVIRONMENT_GET_LANGUAGE:
        *(unsigned *)data = host->io.language < RETRO_LANGUAGE_LAST
                                ? host->io.language
                                : RETRO_LANGUAGE_ENGLISH;
        return true;

    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
        const enum retro_pixel_format format =
            *(const enum retro_pixel_format *)data;

        if (format != RETRO_PIXEL_FORMAT_0RGB1555 &&
            format != RETRO_PIXEL_FORMAT_RGB565 &&
            format != RETRO_PIXEL_FORMAT_XRGB8888)
            return false;
        if ((host->io.supported_pixel_formats &
             GX_LIBRETRO_PIXEL_FORMAT_BIT(format)) == 0U)
            return false;

        host->pixel_format = format;
        return true;
    }

    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *(bool *)data = host->io.can_duplicate_video_frame &&
                        host->io.video_frame != NULL;
        return true;

    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
        *(bool *)data = true;
        return true;

    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: {
        struct retro_log_callback *callback =
            (struct retro_log_callback *)data;
        if (host->io.log_message == NULL)
            return false;
        callback->log = gx_libretro_host_log;
        return true;
    }

    case RETRO_ENVIRONMENT_SET_MESSAGE: {
        const struct retro_message *message =
            (const struct retro_message *)data;
        if (host->io.message != NULL && message->msg != NULL)
            host->io.message(host->io.context, message->msg, message->frames);
        return true;
    }

    case RETRO_ENVIRONMENT_SET_GEOMETRY:
        host->av_info.geometry = *(const struct retro_game_geometry *)data;
        host->av_info_notification_pending = true;
        return true;

    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
        host->av_info = *(const struct retro_system_av_info *)data;
        host->av_info_notification_pending = true;
        return true;

    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
        /* Host has two independent Joypad ports; descriptors are informational. */
        return true;

    default:
        return false;
    }
}

static void gx_libretro_host_video_refresh(const void *data,
                                           unsigned width,
                                           unsigned height,
                                           size_t pitch)
{
    gx_libretro_host *host = gx_active_host;

    if (host == NULL || host->io.video_frame == NULL)
        return;
    if (data == NULL && !host->io.can_duplicate_video_frame)
        return;

    host->io.video_frame(host->io.context, data, width, height, pitch,
                         host->pixel_format);
}

static void gx_libretro_host_audio_sample(int16_t left, int16_t right)
{
    const int16_t samples[2] = { left, right };
    gx_libretro_host *host = gx_active_host;

    if (host != NULL && host->io.audio_frames != NULL)
        (void)host->io.audio_frames(host->io.context, samples, 1U,
                                   host->av_info.timing.sample_rate);
}

static size_t gx_libretro_host_audio_batch(const int16_t *samples,
                                           size_t frames)
{
    gx_libretro_host *host = gx_active_host;

    if (host == NULL || host->io.audio_frames == NULL)
        return 0U;
    return host->io.audio_frames(host->io.context, samples, frames,
                                 host->av_info.timing.sample_rate);
}

static void gx_libretro_host_input_poll(void)
{
    /*
     * gx_libretro_host_run_frame() samples both pads before retro_run().
     * Do not poll again here: libretro input_poll is only a synchronization
     * point for the core, while input_state reads the already-cached snapshots.
     */
}

static int16_t gx_libretro_host_input_state(unsigned port,
                                            unsigned device,
                                            unsigned index,
                                            unsigned id)
{
    gx_libretro_host *host = gx_active_host;
    const gx_libretro_pad_state *state;

    if (host == NULL || port >= 2U)
        return 0;

    state = gx_xsdk_input_port(&host->input, port);
    if (state == NULL || !state->connected)
        return 0;

    device &= RETRO_DEVICE_MASK;
    if (device == RETRO_DEVICE_JOYPAD) {
        if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
            return (int16_t)state->joypad_mask;
        if (id < 16U)
            return gx_controller_libretro_button(state, id) ? 1 : 0;
        return 0;
    }

    if (device == RETRO_DEVICE_ANALOG) {
        if (index >= 2U || id >= 2U)
            return 0;
        return state->analog[index][id];
    }

    return 0;
}

static void gx_libretro_host_log(enum retro_log_level level,
                                 const char *format, ...)
{
    gx_libretro_host *host = gx_active_host;
    char message[512];
    va_list arguments;

    if (host == NULL || host->io.log_message == NULL || format == NULL)
        return;

    va_start(arguments, format);
    (void)vsnprintf(message, sizeof(message), format, arguments);
    va_end(arguments);

    host->io.log_message(host->io.context, level, message);
}

const char *gx_libretro_host_get_option(
    const gx_libretro_host *host, const char *key)
{
    if (host == NULL || !host->initialized)
        return NULL;
    return gx_libretro_core_options_get_variable(&host->options, key);
}

gx_core_settings_status gx_libretro_host_set_option(
    gx_libretro_host *host, const char *key, const char *value)
{
    if (host == NULL || !host->initialized)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;
    return gx_libretro_core_options_set_value(&host->options, key, value);
}

gx_core_settings_status gx_libretro_host_cycle_option(
    gx_libretro_host *host, size_t index, int delta)
{
    if (host == NULL || !host->initialized)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;
    return gx_libretro_core_options_cycle(&host->options, index, delta);
}

gx_core_settings_status gx_libretro_host_reset_options_category(
    gx_libretro_host *host, const char *category)
{
    if (host == NULL || !host->initialized)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;
    return gx_libretro_core_options_reset_category(&host->options, category);
}

gx_core_settings_status gx_libretro_host_reset_all_options(
    gx_libretro_host *host)
{
    if (host == NULL || !host->initialized)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;
    return gx_libretro_core_options_reset_all(&host->options);
}

size_t gx_libretro_host_export_option_overrides(
    const gx_libretro_host *host,
    gx_core_setting_override *overrides,
    size_t capacity,
    bool *truncated)
{
    if (host == NULL || !host->initialized) {
        if (truncated != NULL)
            *truncated = false;
        return 0U;
    }
    return gx_libretro_core_options_export_overrides(
        &host->options, overrides, capacity, truncated);
}

gx_core_settings_status gx_libretro_host_import_option_overrides(
    gx_libretro_host *host,
    const gx_core_setting_override *overrides,
    size_t override_count,
    gx_core_settings_import_report *report)
{
    if (host == NULL || !host->initialized)
        return GX_CORE_SETTINGS_INVALID_ARGUMENT;
    return gx_libretro_core_options_import_overrides(
        &host->options, overrides, override_count, report);
}

void gx_libretro_host_end_frontend_frame(gx_libretro_host *host)
{
    if (host == NULL)
        return;

    host->frame_input_sampled = false;
    host->frame_quick_menu_event = GX_QUICK_MENU_EVENT_NONE;
}
