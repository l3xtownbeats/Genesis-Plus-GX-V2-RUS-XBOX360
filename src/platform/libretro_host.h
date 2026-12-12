#ifndef GX_LIBRETRO_HOST_H
#define GX_LIBRETRO_HOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <libretro.h>

#include "libretro_core_options_adapter.h"
#include "video_settings.h"
#include "xsdk_input.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GX_LIBRETRO_PIXEL_FORMAT_BIT(format) \
    (UINT32_C(1) << (unsigned)(format))

typedef struct gx_libretro_core_api {
    void (*set_environment)(retro_environment_t callback);
    void (*set_video_refresh)(retro_video_refresh_t callback);
    void (*set_audio_sample)(retro_audio_sample_t callback);
    void (*set_audio_sample_batch)(retro_audio_sample_batch_t callback);
    void (*set_input_poll)(retro_input_poll_t callback);
    void (*set_input_state)(retro_input_state_t callback);
    void (*init)(void);
    void (*deinit)(void);
    void (*get_system_info)(struct retro_system_info *info);
    void (*get_system_av_info)(struct retro_system_av_info *info);
    bool (*load_game)(const struct retro_game_info *game);
    void (*unload_game)(void);
    void (*run)(void);
    void (*reset)(void);
} gx_libretro_core_api;

typedef struct gx_libretro_host_io {
    void *context;
    const char *system_directory;
    const char *save_directory;
    unsigned language;
    uint32_t supported_pixel_formats;
    bool can_duplicate_video_frame;

    void (*video_frame)(void *context, const void *data,
                        unsigned width, unsigned height, size_t pitch,
                        enum retro_pixel_format format);
    size_t (*audio_frames)(void *context, const int16_t *samples,
                           size_t frames, double sample_rate);
    void (*message)(void *context, const char *text, unsigned duration_frames);
    void (*log_message)(void *context, enum retro_log_level level,
                        const char *text);
    void (*av_info_changed)(void *context,
                            const struct retro_system_av_info *info);
} gx_libretro_host_io;

typedef enum gx_libretro_host_status {
    GX_LIBRETRO_HOST_OK = 0,
    GX_LIBRETRO_HOST_PAUSED = 1,
    GX_LIBRETRO_HOST_INVALID_ARGUMENT = -1,
    GX_LIBRETRO_HOST_NOT_INITIALIZED = -2,
    GX_LIBRETRO_HOST_ALREADY_LOADED = -3,
    GX_LIBRETRO_HOST_NO_GAME = -4,
    GX_LIBRETRO_HOST_CORE_FAILURE = -5,
    GX_LIBRETRO_HOST_UNSUPPORTED_CONTENT = -6
} gx_libretro_host_status;

typedef struct gx_libretro_host {
    gx_libretro_core_api core;
    gx_libretro_host_io io;
    gx_libretro_core_options_adapter options;
    gx_xsdk_input input;
    gx_video_settings video_settings;
    unsigned ui_theme;
    unsigned ui_scale;

    struct retro_system_info system_info;
    struct retro_system_av_info av_info;
    enum retro_pixel_format pixel_format;

    bool initialized;
    bool game_loaded;
    bool frame_active;
    bool frame_input_sampled;
    bool av_info_notification_pending;
    uint16_t release_gate_buttons[2];
    bool release_gate_analog[2];
    gx_quick_menu_event frame_quick_menu_event;
} gx_libretro_host;

/*
 * Initialize callbacks and libretro core. The core API is a function table so
 * the host can bind statically linked Genesis Plus GX entry points without
 * dynamic loading. All supplied callback contexts remain caller-owned.
 */
gx_libretro_host_status gx_libretro_host_init(
    gx_libretro_host *host,
    const gx_libretro_core_api *core,
    const gx_libretro_host_io *io);

gx_libretro_host_status gx_libretro_host_load_game(
    gx_libretro_host *host, const char *full_rom_path);
void gx_libretro_host_unload_game(gx_libretro_host *host);
void gx_libretro_host_deinit(gx_libretro_host *host);
gx_libretro_host_status gx_libretro_host_reset(gx_libretro_host *host);

/*
 * Samples both physical pads once for the frontend. With no ROM loaded the
 * in-game L3+R3 chord is disabled. During gameplay the chord is processed
 * before retro_run(); input_state reads the cached snapshots.
 * PAUSED means the Quick Menu or a release gate blocks the core.
 */
/* Poll both pads exactly once; a subsequent run_frame reuses this snapshot. */
gx_quick_menu_event gx_libretro_host_poll_input(gx_libretro_host *host);

/* Release the cached input snapshot after the UI frame has consumed it. */
void gx_libretro_host_end_frontend_frame(gx_libretro_host *host);

/* Close Quick Menu from an on-screen Resume action; held inputs stay consumed. */
bool gx_libretro_host_resume_game(gx_libretro_host *host);

gx_libretro_host_status gx_libretro_host_run_frame(
    gx_libretro_host *host,
    gx_quick_menu_event *quick_menu_event);

bool gx_libretro_host_is_loaded(const gx_libretro_host *host);
bool gx_libretro_host_quick_menu_open(const gx_libretro_host *host);
bool gx_libretro_host_core_input_blocked(const gx_libretro_host *host);
const gx_libretro_core_options_adapter *gx_libretro_host_get_options(
    const gx_libretro_host *host);
const char *gx_libretro_host_get_option(
    const gx_libretro_host *host, const char *key);
gx_core_settings_status gx_libretro_host_set_option(
    gx_libretro_host *host, const char *key, const char *value);
gx_core_settings_status gx_libretro_host_cycle_option(
    gx_libretro_host *host, size_t index, int delta);
gx_core_settings_status gx_libretro_host_reset_options_category(
    gx_libretro_host *host, const char *category);
gx_core_settings_status gx_libretro_host_reset_all_options(
    gx_libretro_host *host);
size_t gx_libretro_host_export_option_overrides(
    const gx_libretro_host *host,
    gx_core_setting_override *overrides,
    size_t capacity,
    bool *truncated);
gx_core_settings_status gx_libretro_host_import_option_overrides(
    gx_libretro_host *host,
    const gx_core_setting_override *overrides,
    size_t override_count,
    gx_core_settings_import_report *report);
const gx_xsdk_input *gx_libretro_host_get_input(const gx_libretro_host *host);
const gx_video_settings *gx_libretro_host_get_video_settings(
    const gx_libretro_host *host);
bool gx_libretro_host_set_video_aspect(gx_libretro_host *host,
                                       gx_video_aspect_mode aspect);
bool gx_libretro_host_set_video_smoothing(gx_libretro_host *host,
                                          bool enabled);
bool gx_libretro_host_set_video_shader_profile(
    gx_libretro_host *host, gx_video_shader_profile profile);
unsigned gx_libretro_host_get_stick_deadzone(const gx_libretro_host *host);
bool gx_libretro_host_set_stick_deadzone(gx_libretro_host *host,
                                         unsigned percent);

#ifdef __cplusplus
}
#endif

#endif /* GX_LIBRETRO_HOST_H */
