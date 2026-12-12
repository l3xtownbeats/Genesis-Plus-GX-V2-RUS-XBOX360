#include <cstdio>
#include <cstring>
#include <cstdint>

#ifndef GX_UI_FONT_PATH
#error "GX_UI_FONT_PATH must point to the embedded DejaVu Sans font"
#endif

extern "C" {
extern const unsigned char gx_ui_font_start[];
extern const unsigned char gx_ui_font_end[];
}

__asm__(
    ".section .rodata\n"
    ".balign 4\n"
    ".globl gx_ui_font_start\n"
    "gx_ui_font_start:\n"
    ".incbin \"" GX_UI_FONT_PATH "\"\n"
    ".globl gx_ui_font_end\n"
    "gx_ui_font_end:\n"
    ".previous\n"
);

#include <xsdk/display.h>
#include <xsdk/gpu.h>
#include <xsdk/kernel.h>
#include <xsdk/present.h>
#include <xsdk/splash.h>

#include "imgui.h"
#include "backends/imgui_impl_xsdk.h"

#include "audio_output.hpp"
#include "video_output.hpp"
#include "xsdk_persistence.h"
#include "launcher_state_store.h"

extern "C" {
#include "libretro_host.h"
#include "libretro_static_core_bindings.h"
#include "launcher_model.h"
#include "rom_catalog.h"
#include "settings_menu.h"
}

namespace {

constexpr unsigned kDisplayWidth = 1280U;
constexpr unsigned kDisplayHeight = 720U;
constexpr std::size_t kMaxRoms = 512U;
constexpr const char *kRomRoot = "game:/Roms";
constexpr const char *kSystemRoot = "game:/system";
constexpr const char *kSaveRoot = "game:/saves";
constexpr const char *kSettingsPath = "game:/settings.cfg";
constexpr const char *kLauncherStatePath = "game:/launcher_state.dat";
constexpr const char *kLauncherStateTempPath = "game:/launcher_state.tmp";

static gx_libretro_host g_host;
static gx_settings_menu g_settings_menu;
static char g_rom_search[GX_LAUNCHER_SEARCH_MAX] = {};
static int g_settings_repeat_direction = 0;
static unsigned g_settings_repeat_frames = 0U;
static bool g_settings_chord_latched = false;
static gx_rom_entry g_rom_entries[kMaxRoms];
static bool g_favorites[kMaxRoms];
static uint64_t g_last_played[kMaxRoms];
static std::size_t g_view_indices[kMaxRoms];
static gx_launcher_model g_library;
static gx_rom_scan_result g_scan_result;
static gx_rom_scan_status g_scan_status = GX_ROM_SCAN_ROOT_ERROR;
static GxVideoOutput g_video;
static GxAudioOutput g_audio;
static gx_xsdk_persistence g_persistence;
static gx_xsdk_persistence_workspace g_persistence_workspace;
static char g_launcher_state_buffer[GX_LAUNCHER_STATE_BUFFER_BYTES];
static bool g_state_favorites_temp[kMaxRoms];
static uint64_t g_state_played_temp[kMaxRoms];
static bool g_persistence_ready = false;
static bool g_settings_saved_notice = false;
static bool g_library_ready = false;
static bool g_quit = false;
static bool g_settings_page = false;
static bool g_authors_page = false;
static bool g_achievements_page = false;

/* One selected-game cover is cached; no background decoding or GPU work in core callbacks. */
static constexpr unsigned kCoverTextureSize = 256U;
static XsdkTexture g_cover_texture;
static uint32_t g_cover_pixels[kCoverTextureSize * kCoverTextureSize];
static bool g_cover_texture_allocated = false;
static bool g_cover_valid = false;
static bool g_cover_drawn = false;
static uint32_t g_cover_fence = 0U;
static unsigned g_cover_width = 0U;
static unsigned g_cover_height = 0U;
static char g_cover_cached_rom[GX_ROM_PATH_MAX] = {};

static bool g_exit_confirmation = false;
static bool g_reset_confirmation = false;
static unsigned g_width = kDisplayWidth;
static unsigned g_height = kDisplayHeight;
static uint16_t g_previous_buttons = 0U;
static bool g_gpu_ready = false;
static bool g_present_ready = false;
static bool g_video_ready = false;
static bool g_audio_ready = false;
static bool g_imgui_context_ready = false;
static bool g_imgui_backend_ready = false;
static ImGuiStyle g_base_style;
static bool g_base_style_ready = false;
static bool g_core_ready = false;

static void video_callback(void *, const void *data, unsigned width,
                           unsigned height, std::size_t pitch,
                           enum retro_pixel_format format)
{
    g_video.submit_frame(data, width, height, pitch, format);
}

static std::size_t audio_callback(void *, const int16_t *samples,
                                  std::size_t frames, double sample_rate)
{
    return g_audio.submit(samples, frames, sample_rate);
}

static void core_message(void *, const char *message, unsigned)
{
    if (message != nullptr)
        std::printf("[Genesis] %s\n", message);
}

static void core_log(void *, enum retro_log_level, const char *message)
{
    if (message != nullptr)
        std::printf("[Genesis core] %s", message);
}

static void av_info_changed(void *, const struct retro_system_av_info *)
{
    /* The XEX keeps a fixed 720p display; the game viewport follows core geometry. */
}

static void setup_style()
{
    ImGuiIO &io = ImGui::GetIO();
    ImFontConfig font_config;
    font_config.FontDataOwnedByAtlas = false;
    font_config.OversampleH = 1;
    font_config.OversampleV = 1;
    static const ImWchar glyph_ranges[] = {
        0x0020, 0x00FF, /* Basic Latin and Latin Supplement. */
        0x0400, 0x052F, /* Cyrillic, including Russian and Ukrainian. */
        0x2000, 0x206F, /* General punctuation: em dash, quotes, separators. */
        0x2190, 0x21FF, /* Navigation arrows. */
        0x2605, 0x2606, /* Favourite stars. */
        0
    };
    const int font_bytes = static_cast<int>(
        reinterpret_cast<std::uintptr_t>(gx_ui_font_end) -
        reinterpret_cast<std::uintptr_t>(gx_ui_font_start));
    if (font_bytes > 0 &&
        io.Fonts->AddFontFromMemoryTTF(
            const_cast<unsigned char *>(gx_ui_font_start),
            font_bytes, 18.0f, &font_config, glyph_ranges) == nullptr) {
        std::printf("[Genesis] Failed to create the Russian UI font atlas\n");
    }

    ImGuiStyle &style = ImGui::GetStyle();
    style.WindowRounding = 8.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 6.0f;
    style.ScrollbarRounding = 8.0f;
    style.GrabRounding = 5.0f;
    style.WindowPadding = ImVec2(22.0f, 18.0f);
    style.FramePadding = ImVec2(13.0f, 9.0f);
    style.ItemSpacing = ImVec2(10.0f, 10.0f);
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.Colors[ImGuiCol_Text] = ImVec4(0.91f, 0.92f, 0.93f, 1.0f);
    style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.43f, 0.47f, 0.52f, 1.0f);
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.035f, 0.047f, 0.067f, 1.0f);
    style.Colors[ImGuiCol_ChildBg] = ImVec4(0.055f, 0.067f, 0.090f, 1.0f);
    style.Colors[ImGuiCol_PopupBg] = ImVec4(0.055f, 0.067f, 0.090f, 0.98f);
    style.Colors[ImGuiCol_Border] = ImVec4(0.24f, 0.25f, 0.26f, 0.60f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.09f, 0.11f, 0.14f, 1.0f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.12f, 0.13f, 0.15f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.28f, 0.24f, 0.17f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.38f, 0.31f, 0.20f, 1.0f);
    style.Colors[ImGuiCol_Header] = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);
    style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.30f, 0.25f, 0.17f, 1.0f);
    style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.38f, 0.31f, 0.20f, 1.0f);
    style.Colors[ImGuiCol_CheckMark] = ImVec4(0.82f, 0.69f, 0.43f, 1.0f);
    style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.82f, 0.69f, 0.43f, 1.0f);
    style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.94f, 0.79f, 0.53f, 1.0f);
    style.Colors[ImGuiCol_NavHighlight] = ImVec4(0.88f, 0.73f, 0.46f, 0.95f);
    g_base_style = style;
    g_base_style_ready = true;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
}

static void apply_menu_style()
{
    if (!g_base_style_ready || !g_host.initialized)
        return;

    ImGuiStyle &style = ImGui::GetStyle();
    ImGuiIO &io = ImGui::GetIO();
    const unsigned theme = g_host.ui_theme <= 2U ? g_host.ui_theme : 0U;
    const unsigned scale = g_host.ui_scale <= 2U ? g_host.ui_scale : 0U;
    const float scale_factor = scale == 1U ? 0.90f : (scale == 2U ? 1.12f : 1.0f);

    style = g_base_style;
    style.ScaleAllSizes(scale_factor);
    io.FontGlobalScale = scale_factor;

    if (theme == 1U) {
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.025f, 0.045f, 0.075f, 1.0f);
        style.Colors[ImGuiCol_ChildBg] = ImVec4(0.045f, 0.075f, 0.115f, 1.0f);
        style.Colors[ImGuiCol_PopupBg] = ImVec4(0.045f, 0.075f, 0.115f, 0.98f);
        style.Colors[ImGuiCol_FrameBg] = ImVec4(0.075f, 0.12f, 0.18f, 1.0f);
        style.Colors[ImGuiCol_Button] = ImVec4(0.09f, 0.16f, 0.23f, 1.0f);
        style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.12f, 0.31f, 0.43f, 1.0f);
        style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.10f, 0.40f, 0.55f, 1.0f);
        style.Colors[ImGuiCol_Header] = ImVec4(0.08f, 0.17f, 0.25f, 1.0f);
        style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.10f, 0.29f, 0.40f, 1.0f);
        style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.10f, 0.39f, 0.52f, 1.0f);
        style.Colors[ImGuiCol_CheckMark] = ImVec4(0.35f, 0.76f, 0.92f, 1.0f);
        style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.35f, 0.76f, 0.92f, 1.0f);
        style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.55f, 0.86f, 0.96f, 1.0f);
        style.Colors[ImGuiCol_NavHighlight] = ImVec4(0.35f, 0.76f, 0.92f, 0.95f);
    } else if (theme == 2U) {
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.035f, 0.050f, 0.050f, 1.0f);
        style.Colors[ImGuiCol_ChildBg] = ImVec4(0.055f, 0.075f, 0.070f, 1.0f);
        style.Colors[ImGuiCol_PopupBg] = ImVec4(0.055f, 0.075f, 0.070f, 0.98f);
        style.Colors[ImGuiCol_FrameBg] = ImVec4(0.085f, 0.12f, 0.105f, 1.0f);
        style.Colors[ImGuiCol_Button] = ImVec4(0.10f, 0.15f, 0.13f, 1.0f);
        style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.12f, 0.29f, 0.21f, 1.0f);
        style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.15f, 0.40f, 0.29f, 1.0f);
        style.Colors[ImGuiCol_Header] = ImVec4(0.08f, 0.16f, 0.12f, 1.0f);
        style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.10f, 0.28f, 0.19f, 1.0f);
        style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.14f, 0.38f, 0.26f, 1.0f);
        style.Colors[ImGuiCol_CheckMark] = ImVec4(0.40f, 0.78f, 0.57f, 1.0f);
        style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.40f, 0.78f, 0.57f, 1.0f);
        style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.56f, 0.88f, 0.68f, 1.0f);
        style.Colors[ImGuiCol_NavHighlight] = ImVec4(0.40f, 0.78f, 0.57f, 0.95f);
    }
}

static bool setup_core()
{
    gx_libretro_core_api core = {};
    if (!gx_libretro_static_core_api_bind(&core))
        return false;

    gx_libretro_host_io io = {};
    io.system_directory = kSystemRoot;
    io.save_directory = kSaveRoot;
    io.language = RETRO_LANGUAGE_RUSSIAN;
    io.supported_pixel_formats =
        GX_LIBRETRO_PIXEL_FORMAT_BIT(RETRO_PIXEL_FORMAT_0RGB1555) |
        GX_LIBRETRO_PIXEL_FORMAT_BIT(RETRO_PIXEL_FORMAT_RGB565);
    io.can_duplicate_video_frame = false;
    io.video_frame = video_callback;
    io.audio_frames = audio_callback;
    io.message = core_message;
    io.log_message = core_log;
    io.av_info_changed = av_info_changed;

    return gx_libretro_host_init(&g_host, &core, &io) == GX_LIBRETRO_HOST_OK;
}

static void load_launcher_state()
{
    gx_config_file_ops *ops = &g_persistence.file_ops;
    size_t bytes_read = 0U;
    const int exists = ops->exists(ops->context, kLauncherStatePath);

    std::memset(g_state_favorites_temp, 0, sizeof(g_state_favorites_temp));
    std::memset(g_state_played_temp, 0, sizeof(g_state_played_temp));
    if (exists != 1)
        return;

    if (ops->read_all(ops->context, kLauncherStatePath,
                      g_launcher_state_buffer,
                      sizeof(g_launcher_state_buffer), &bytes_read) != 0 ||
        !gx_launcher_state_decode(g_launcher_state_buffer, bytes_read,
                                  g_rom_entries, g_state_favorites_temp,
                                  g_state_played_temp, g_scan_result.count)) {
        std::printf("[Genesis] Launcher state invalid; defaults retained\n");
        return;
    }

    std::memcpy(g_favorites, g_state_favorites_temp,
                sizeof(bool) * g_scan_result.count);
    std::memcpy(g_last_played, g_state_played_temp,
                sizeof(uint64_t) * g_scan_result.count);
}

static bool save_launcher_state()
{
    gx_config_file_ops *ops = &g_persistence.file_ops;
    size_t bytes_written = 0U;

    if (!g_persistence_ready || !g_library_ready ||
        g_scan_status != GX_ROM_SCAN_OK || g_scan_result.count == 0U)
        return false;
    if (!gx_launcher_state_encode(g_rom_entries, g_favorites, g_last_played,
                                  g_scan_result.count, g_launcher_state_buffer,
                                  sizeof(g_launcher_state_buffer),
                                  &bytes_written))
        return false;

    if (ops->write_all(ops->context, kLauncherStateTempPath,
                       g_launcher_state_buffer, bytes_written) != 0) {
        std::printf("[Genesis] Launcher state temporary write failed\n");
        return false;
    }
    if (ops->rename_file(ops->context, kLauncherStateTempPath,
                         kLauncherStatePath) != 0) {
        (void)ops->remove_file(ops->context, kLauncherStateTempPath);
        std::printf("[Genesis] Launcher state replace failed\n");
        return false;
    }
    return true;
}

static void scan_rom_library()
{
    /* Preserve the previous path-keyed state before rebuilding index order. */
    if (g_library_ready && g_persistence_ready)
        (void)save_launcher_state();
    std::memset(g_rom_entries, 0, sizeof(g_rom_entries));
    std::memset(g_favorites, 0, sizeof(g_favorites));
    std::memset(g_last_played, 0, sizeof(g_last_played));
    std::memset(&g_scan_result, 0, sizeof(g_scan_result));

    g_scan_status = gx_rom_catalog_scan(
        kRomRoot,
        g_host.system_info.valid_extensions,
        g_rom_entries,
        kMaxRoms,
        3U,
        &g_scan_result);

    if (g_persistence_ready)
        load_launcher_state();

    const gx_launcher_model_status status = gx_launcher_model_init(
        &g_library, g_rom_entries, g_favorites, g_last_played,
        g_scan_result.count, g_view_indices, kMaxRoms);
    g_library_ready = status != GX_LAUNCHER_MODEL_INVALID_ARGUMENT;
}

static bool save_settings(bool force)
{
    gx_config_status status;

    if (!g_persistence_ready)
        return false;
    if (!force && !gx_xsdk_persistence_is_dirty(&g_persistence))
        return true;

    status = gx_xsdk_persistence_save(&g_persistence);
    if (status == GX_CONFIG_OK) {
        g_settings_saved_notice = true;
        std::printf("[Genesis] Settings saved to %s\n", kSettingsPath);
        return true;
    }

    g_settings_saved_notice = false;
    std::printf("[Genesis] Settings save failed (%d)\n",
                static_cast<int>(status));
    return false;
}

static void mark_settings_dirty()
{
    if (g_persistence_ready) {
        gx_xsdk_persistence_mark_dirty(&g_persistence);
        g_settings_saved_notice = false;
    }
}

static_assert(static_cast<unsigned>(GX_VIDEO_SHADER_PROFILE_COUNT) ==
              static_cast<unsigned>(GX_SHADER_PROFILE_COUNT),
              "Persisted video shader IDs must match the Xenos renderer");

static void apply_video_shader_profile()
{
    const gx_video_settings *video =
        gx_libretro_host_get_video_settings(&g_host);
    if (video == nullptr)
        return;

    if (!g_video.set_shader_profile(
            static_cast<GxShaderProfile>(video->shader_profile))) {
        /* Never display a selected effect which this XEX failed to load. */
        (void)gx_libretro_host_set_video_shader_profile(
            &g_host, GX_VIDEO_SHADER_PIXEL_PERFECT);
        (void)g_video.set_shader_profile(GX_SHADER_PROFILE_PIXEL_PERFECT);
        mark_settings_dirty();
    }
}

static void settings_changed(void *)
{
    mark_settings_dirty();
    apply_video_shader_profile();
}

static void load_settings()
{
    gx_config_status status;

    if (!gx_xsdk_persistence_init(
            &g_persistence, &g_host, kSettingsPath,
            &g_persistence_workspace)) {
        std::printf("[Genesis] Settings persistence initialization failed\n");
        return;
    }

    g_persistence_ready = true;
    status = gx_xsdk_persistence_load(&g_persistence);
    if (status == GX_CONFIG_RECOVERED_BACKUP) {
        std::printf("[Genesis] Settings recovered from backup\n");
    } else if (status != GX_CONFIG_OK && status != GX_CONFIG_NOT_FOUND) {
        std::printf("[Genesis] Settings load failed (%d); defaults retained\n",
                    static_cast<int>(status));
    }
}

static bool start_selected_rom()
{
    const gx_rom_entry *entry = gx_launcher_model_current(&g_library);
    if (entry == nullptr)
        return false;

    (void)save_settings(false);
    if (gx_libretro_host_load_game(&g_host, entry->path) != GX_LIBRETRO_HOST_OK)
        return false;

    (void)gx_launcher_model_mark_played(&g_library);
    (void)save_launcher_state();
    return true;
}

static void handle_settings_input(const INPUT_STATE &physical,
                                  uint16_t pressed)
{
    gx_settings_menu_result result = GX_SETTINGS_MENU_NO_CHANGE;
    const uint16_t held = physical.gamepad.buttons;
    /* Either analog stick can navigate settings; prefer the left stick when both move. */
    const int16_t left_x = physical.gamepad.thumb_lx;
    const int16_t left_y = physical.gamepad.thumb_ly;
    const int16_t right_x = physical.gamepad.thumb_rx;
    const int16_t right_y = physical.gamepad.thumb_ry;
    const bool left_active = left_x > 18000 || left_x < -18000 ||
                             left_y > 18000 || left_y < -18000;
    const int16_t stick_x = left_active ? left_x : right_x;
    const int16_t stick_y = left_active ? left_y : right_y;
    int direction = 0;
    gx_settings_menu_input navigation = GX_SETTINGS_INPUT_UP;

    /* Edge-trigger once, then repeat at a controlled rate while held. */
    if ((held & INPUT_GAMEPAD_DPAD_UP) != 0U || stick_y > 18000) {
        direction = 1;
        navigation = GX_SETTINGS_INPUT_UP;
    } else if ((held & INPUT_GAMEPAD_DPAD_DOWN) != 0U || stick_y < -18000) {
        direction = 2;
        navigation = GX_SETTINGS_INPUT_DOWN;
    } else if ((held & INPUT_GAMEPAD_DPAD_LEFT) != 0U || stick_x < -18000) {
        direction = 3;
        navigation = GX_SETTINGS_INPUT_LEFT;
    } else if ((held & INPUT_GAMEPAD_DPAD_RIGHT) != 0U || stick_x > 18000) {
        direction = 4;
        navigation = GX_SETTINGS_INPUT_RIGHT;
    }

    if (direction == 0) {
        g_settings_repeat_direction = 0;
        g_settings_repeat_frames = 0U;
    } else {
        const bool direction_changed =
            direction != g_settings_repeat_direction;
        if (direction_changed) {
            g_settings_repeat_direction = direction;
            g_settings_repeat_frames = 0U;
        } else if (g_settings_repeat_frames < 18U) {
            ++g_settings_repeat_frames;
        } else if (((g_settings_repeat_frames - 18U) % 5U) == 0U) {
            result = gx_settings_menu_handle_input(&g_settings_menu, navigation);
            ++g_settings_repeat_frames;
        } else {
            ++g_settings_repeat_frames;
        }

        if (direction_changed)
            result = gx_settings_menu_handle_input(&g_settings_menu, navigation);
    }

    if ((pressed & INPUT_GAMEPAD_A) != 0U)
        result = gx_settings_menu_handle_input(
            &g_settings_menu, GX_SETTINGS_INPUT_CONFIRM);

    if ((pressed & INPUT_GAMEPAD_B) != 0U) {
        result = gx_settings_menu_handle_input(
            &g_settings_menu, GX_SETTINGS_INPUT_BACK);
        if (result == GX_SETTINGS_MENU_CLOSED) {
            g_settings_page = false;
            (void)save_settings(false);
        }
    }

    (void)result;
}
static void toggle_launcher_settings()
{
    const bool leaving_settings = g_settings_page;
    g_settings_page = !g_settings_page;
    if (leaving_settings) {
        (void)save_settings(false);
    } else {
        (void)gx_settings_menu_show(&g_settings_menu);
        g_settings_repeat_direction = 0;
        g_settings_repeat_frames = 0U;
    }
}

static void process_launcher_input()
{
    const INPUT_STATE &physical = g_host.input.physical[0];
    const uint16_t buttons = physical.gamepad.buttons;
    const uint16_t pressed =
        static_cast<uint16_t>(buttons & ~g_previous_buttons);

    /* START and the L3+R3 chord open settings on the initial press.
     * The latch prevents repeat toggles until both stick clicks are released.
     * SELECT/START remain untouched while a ROM is running. */
    const bool start_pressed = (pressed & INPUT_GAMEPAD_START) != 0U;
    if (start_pressed)
        toggle_launcher_settings();

    const uint16_t stick_clicks = INPUT_GAMEPAD_LEFT_THUMB |
                                  INPUT_GAMEPAD_RIGHT_THUMB;
    const bool chord_down = (buttons & stick_clicks) == stick_clicks;
    if (chord_down && !g_settings_chord_latched) {
        if (!start_pressed)
            toggle_launcher_settings();
        g_settings_chord_latched = true;
    } else if (!chord_down) {
        g_settings_chord_latched = false;
    }

    if (g_settings_page) {
        handle_settings_input(physical, pressed);
    } else {
        if ((pressed & INPUT_GAMEPAD_X) != 0U &&
            gx_launcher_model_current(&g_library) != nullptr)
        {
            (void)gx_launcher_model_toggle_favorite(&g_library);
            (void)save_launcher_state();
        }
        if ((pressed & INPUT_GAMEPAD_Y) != 0U) {
            const unsigned next =
                (static_cast<unsigned>(g_library.sort) + 1U) % 4U;
            (void)gx_launcher_model_set_sort(
                &g_library, static_cast<gx_launcher_sort>(next));
        }
        if ((pressed & INPUT_GAMEPAD_BACK) != 0U) {
            if (g_authors_page)
                g_authors_page = false;
            else if (g_achievements_page)
                g_achievements_page = false;
            else
                g_exit_confirmation = true;
        }
    }

    /* Settings writes are deferred until an explicit exit/save point. */
    g_previous_buttons = buttons;
}


static void draw_header();

static uint16_t read_u16_le(const unsigned char *p)
{
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8U));
}

static uint32_t read_u32_le(const unsigned char *p)
{
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8U) |
           (static_cast<uint32_t>(p[2]) << 16U) |
           (static_cast<uint32_t>(p[3]) << 24U);
}

/* Artwork contract: an uncompressed 24/32-bit BMP next to the ROM as
 * <rom filename>.bmp, for example Sonic.bin.bmp. Max decoded size: 256x256. */
static bool load_selected_cover(const gx_rom_entry *entry)
{
    char cover_path[GX_ROM_PATH_MAX + 8U];
    unsigned char header[54];
    unsigned char row[1024];
    FILE *file;
    uint32_t pixel_offset;
    int32_t width;
    int32_t signed_height;
    uint32_t raw_height;
    unsigned height;
    unsigned bits_per_pixel;
    unsigned bytes_per_pixel;
    unsigned row_bytes;
    unsigned y;

    if (entry == nullptr)
        return false;
    if (std::strcmp(g_cover_cached_rom, entry->path) == 0)
        return g_cover_valid;

    if (g_cover_texture_allocated &&
        !xsdk_gpu_fence_done(g_cover_fence))
        return false;

    if (g_cover_texture_allocated) {
        xsdk_texture_free(&g_cover_texture);
        g_cover_texture_allocated = false;
    }
    g_cover_valid = false;
    g_cover_width = 0U;
    g_cover_height = 0U;

    const std::size_t path_length = std::strlen(entry->path);
    if (path_length + sizeof(".bmp") > sizeof(cover_path))
        return false;
    std::memcpy(cover_path, entry->path, path_length);
    std::memcpy(cover_path + path_length, ".bmp", sizeof(".bmp"));

    file = std::fopen(cover_path, "rb");
    if (file == nullptr) {
        std::strncpy(g_cover_cached_rom, entry->path,
                     sizeof(g_cover_cached_rom) - 1U);
        g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
        return false;
    }

    if (std::fread(header, 1U, sizeof(header), file) != sizeof(header) ||
        header[0] != 'B' || header[1] != 'M') {
        std::fclose(file);
        std::strncpy(g_cover_cached_rom, entry->path,
                     sizeof(g_cover_cached_rom) - 1U);
        g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
        return false;
    }

    pixel_offset = read_u32_le(header + 10U);
    width = static_cast<int32_t>(read_u32_le(header + 18U));
    raw_height = read_u32_le(header + 22U);
    signed_height = static_cast<int32_t>(raw_height);
    bits_per_pixel = read_u16_le(header + 28U);

    if (read_u16_le(header + 26U) != 1U ||
        (bits_per_pixel != 24U && bits_per_pixel != 32U) ||
        read_u32_le(header + 30U) != 0U ||
        width <= 0 || width > static_cast<int32_t>(kCoverTextureSize) ||
        raw_height == 0U || raw_height == 0x80000000U) {
        std::fclose(file);
        std::strncpy(g_cover_cached_rom, entry->path,
                     sizeof(g_cover_cached_rom) - 1U);
        g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
        return false;
    }

    height = static_cast<unsigned>(signed_height < 0 ?
        -signed_height : signed_height);
    if (height > kCoverTextureSize) {
        std::fclose(file);
        std::strncpy(g_cover_cached_rom, entry->path,
                     sizeof(g_cover_cached_rom) - 1U);
        g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
        return false;
    }

    bytes_per_pixel = bits_per_pixel / 8U;
    row_bytes = ((static_cast<unsigned>(width) * bytes_per_pixel + 3U) / 4U) * 4U;
    if (row_bytes > sizeof(row) ||
        std::fseek(file, static_cast<long>(pixel_offset), SEEK_SET) != 0) {
        std::fclose(file);
        std::strncpy(g_cover_cached_rom, entry->path,
                     sizeof(g_cover_cached_rom) - 1U);
        g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
        return false;
    }

    for (unsigned i = 0U; i < kCoverTextureSize * kCoverTextureSize; ++i)
        g_cover_pixels[i] = 0xFF10151EU;

    for (y = 0U; y < height; ++y) {
        if (std::fread(row, 1U, row_bytes, file) != row_bytes) {
            std::fclose(file);
            std::strncpy(g_cover_cached_rom, entry->path,
                         sizeof(g_cover_cached_rom) - 1U);
            g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
            return false;
        }
        const unsigned destination_y = signed_height < 0 ?
            y : (height - 1U - y);
        for (unsigned x = 0U; x < static_cast<unsigned>(width); ++x) {
            const unsigned char *pixel = row + x * bytes_per_pixel;
            g_cover_pixels[destination_y * kCoverTextureSize + x] =
                0xFF000000U |
                (static_cast<uint32_t>(pixel[2]) << 16U) |
                (static_cast<uint32_t>(pixel[1]) << 8U) |
                static_cast<uint32_t>(pixel[0]);
        }
    }
    std::fclose(file);

    const NTSTATUS status = xsdk_texture_create(
        &g_cover_texture, XSDK_FORMAT_A8R8G8B8,
        kCoverTextureSize, kCoverTextureSize, 1U, true);
    if (!NT_SUCCESS(status)) {
        std::strncpy(g_cover_cached_rom, entry->path,
                     sizeof(g_cover_cached_rom) - 1U);
        g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
        return false;
    }

    g_cover_texture_allocated = true;
    xsdk_texture_upload_rows(
        &g_cover_texture, 0U, 0U, kCoverTextureSize,
        g_cover_pixels, kCoverTextureSize * sizeof(uint32_t));
    g_cover_width = static_cast<unsigned>(width);
    g_cover_height = height;
    g_cover_valid = true;
    std::strncpy(g_cover_cached_rom, entry->path,
                 sizeof(g_cover_cached_rom) - 1U);
    g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
    return true;
}

static void draw_selected_cover(const gx_rom_entry *entry)
{
    if (!load_selected_cover(entry)) {
        ImGui::BeginChild("##artwork-placeholder", ImVec2(-1.0f, 174.0f), true);
        ImGui::SetCursorPosY(48.0f);
        ImGui::SetCursorPosX(24.0f);
        ImGui::TextColored(ImVec4(0.88f, 0.73f, 0.46f, 1.0f),
                           "GENESIS  /  16-BIT");
        ImGui::SetCursorPosX(24.0f);
        ImGui::TextDisabled("ОБЛОЖКА НЕ ДОБАВЛЕНА");
        ImGui::EndChild();
        return;
    }

    ImGui::BeginChild("##game-cover", ImVec2(-1.0f, 174.0f), true);
    const float max_width = ImGui::GetContentRegionAvail().x;
    const float max_height = ImGui::GetContentRegionAvail().y;
    float scale = max_width / static_cast<float>(g_cover_width);
    const float height_scale = max_height / static_cast<float>(g_cover_height);
    if (height_scale < scale)
        scale = height_scale;
    const float image_width = static_cast<float>(g_cover_width) * scale;
    const float image_height = static_cast<float>(g_cover_height) * scale;
    ImGui::SetCursorPos(ImVec2(
        (max_width - image_width) * 0.5f,
        (max_height - image_height) * 0.5f));
    ImGui::Image(
        static_cast<ImTextureID>(reinterpret_cast<intptr_t>(
            &g_cover_texture)),
        ImVec2(image_width, image_height),
        ImVec2(0.0f, 0.0f),
        ImVec2(static_cast<float>(g_cover_width) / kCoverTextureSize,
               static_cast<float>(g_cover_height) / kCoverTextureSize));
    g_cover_drawn = true;
    ImGui::EndChild();
}

static void draw_achievements()
{
    draw_header();
    std::size_t played = 0U;
    std::size_t favorites = 0U;
    for (std::size_t i = 0U; i < g_scan_result.count; ++i) {
        if (g_last_played[i] != 0U)
            ++played;
        if (g_favorites[i])
            ++favorites;
    }

    struct Achievement {
        const char *title;
        const char *description;
        std::size_t progress;
        std::size_t target;
    };
    const Achievement achievements[] = {
        {"ПЕРВОЕ ЗНАКОМСТВО", "Добавьте хотя бы одну игру в библиотеку.",
         g_scan_result.count, 1U},
        {"ПЕРВЫЙ СТАРТ", "Запустите свою первую игру.",
         played, 1U},
        {"ЛЮБИМЧИК", "Добавьте первую игру в избранное.",
         favorites, 1U},
        {"ПЯТЬ ПРИКЛЮЧЕНИЙ", "Запустите пять разных игр.",
         played, 5U},
        {"КОЛЛЕКЦИОНЕР", "Соберите десять игр в избранном.",
         favorites, 10U},
        {"БОЛЬШАЯ КОЛЛЕКЦИЯ", "Добавьте 50 поддерживаемых ROM.",
         g_scan_result.count, 50U}
    };

    ImGui::SetCursorPos(ImVec2(32.0f, 88.0f));
    ImGui::BeginChild("##achievements-panel", ImVec2(1216.0f, 560.0f), true);
    ImGui::TextColored(ImVec4(0.88f, 0.73f, 0.46f, 1.0f),
                       "ДОСТИЖЕНИЯ");
    ImGui::SameLine();
    ImGui::TextDisabled("ЛОКАЛЬНЫЙ ПРОФИЛЬ  /  OFFLINE");
    ImGui::Separator();
    ImGui::Text("ИГРЫ В БИБЛИОТЕКЕ: %u     ЗАПУЩЕНО: %u     ИЗБРАННОЕ: %u",
        static_cast<unsigned>(g_scan_result.count),
        static_cast<unsigned>(played),
        static_cast<unsigned>(favorites));
    ImGui::Spacing();

    for (const Achievement &achievement : achievements) {
        const bool unlocked = achievement.progress >= achievement.target;
        ImGui::BeginChild(achievement.title, ImVec2(0.0f, 62.0f), true);
        ImGui::TextColored(
            unlocked ? ImVec4(0.88f, 0.73f, 0.46f, 1.0f) :
                       ImVec4(0.55f, 0.58f, 0.64f, 1.0f),
            "%s  %s", unlocked ? "★" : "○", achievement.title);
        ImGui::SameLine();
        ImGui::TextDisabled("%u / %u",
            static_cast<unsigned>(achievement.progress),
            static_cast<unsigned>(achievement.target));
        ImGui::TextWrapped("%s", achievement.description);
        ImGui::EndChild();
    }
    ImGui::TextDisabled(
        "Прогресс рассчитывается по локальной библиотеке и истории запусков. "
        "Сетевые сервисы достижений не подключены.");
    ImGui::EndChild();
}

static void draw_header()
{
    ImGui::SetCursorPos(ImVec2(26.0f, 17.0f));
    ImGui::TextColored(ImVec4(0.88f, 0.73f, 0.46f, 1.0f), "GENESIS PLUS GX");
    ImGui::SameLine(300.0f);
    if (ImGui::Button("ИГРЫ", ImVec2(120.0f, 42.0f))) {
        if (g_settings_page)
            (void)save_settings(false);
        g_settings_page = false;
        g_authors_page = false;
        g_achievements_page = false;
    }
    ImGui::SameLine();
    if (ImGui::Button("НАСТРОЙКИ", ImVec2(170.0f, 42.0f))) {
        if (!g_settings_page)
            (void)gx_settings_menu_show(&g_settings_menu);
        g_settings_page = true;
        g_authors_page = false;
        g_achievements_page = false;
    }
    ImGui::SameLine();
    if (ImGui::Button("ДОСТИЖЕНИЯ", ImVec2(160.0f, 42.0f))) {
        if (g_settings_page)
            (void)save_settings(false);
        g_settings_page = false;
        g_authors_page = false;
        g_achievements_page = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("АВТОРЫ", ImVec2(110.0f, 42.0f))) {
        if (g_settings_page)
            (void)save_settings(false);
        g_settings_page = false;
        g_achievements_page = false;
        g_authors_page = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("ВЫХОД", ImVec2(90.0f, 42.0f)))
        g_exit_confirmation = true;
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 150.0f);
    ImGui::TextDisabled("%u ИГР",
        static_cast<unsigned>(g_scan_result.count));
    ImGui::Separator();
}

static void draw_game_library()
{
    draw_header();

    /* NOIR / CHAMPAGNE launcher: fixed 720p-safe geometry, no costly effects. */
    ImGui::SetCursorPos(ImVec2(24.0f, 82.0f));
    ImGui::BeginChild("##library-filter", ImVec2(222.0f, 566.0f), true);
    ImGui::TextColored(ImVec4(0.88f, 0.73f, 0.46f, 1.0f), "КОЛЛЕКЦИЯ");
    ImGui::TextDisabled("%u ИГР В БИБЛИОТЕКЕ",
        static_cast<unsigned>(g_scan_result.count));
    ImGui::Separator();

    const auto category_button = [](const char *label,
                                    gx_launcher_filter filter) {
        const bool active = g_library.filter == filter;
        if (active)
            ImGui::PushStyleColor(ImGuiCol_Button,
                ImVec4(0.31f, 0.25f, 0.16f, 1.0f));
        const bool clicked = ImGui::Button(label, ImVec2(-1.0f, 48.0f));
        if (active)
            ImGui::PopStyleColor();
        if (clicked)
            (void)gx_launcher_model_set_filter(&g_library, filter);
    };
    category_button("ВСЕ ИГРЫ", GX_LAUNCHER_FILTER_ALL);
    category_button("НЕДАВНИЕ", GX_LAUNCHER_FILTER_RECENT);
    category_button("ИЗБРАННОЕ", GX_LAUNCHER_FILTER_FAVORITES);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f), "СОРТИРОВКА");
    static const char *sort_names[] = {
        "ИМЯ: А — Я", "ИМЯ: Я — А", "СНАЧАЛА НЕДАВНИЕ", "СНАЧАЛА БОЛЬШИЕ"
    };
    const unsigned sort_index = static_cast<unsigned>(g_library.sort);
    ImGui::TextWrapped("%s", sort_names[sort_index < 4U ? sort_index : 0U]);
    if (ImGui::Button("ИЗМЕНИТЬ [Y]", ImVec2(-1.0f, 42.0f))) {
        const unsigned next = (sort_index + 1U) % 4U;
        (void)gx_launcher_model_set_sort(
            &g_library, static_cast<gx_launcher_sort>(next));
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::SetCursorPos(ImVec2(260.0f, 82.0f));
    ImGui::BeginChild("##library-games", ImVec2(590.0f, 566.0f), true);
    ImGui::TextColored(ImVec4(0.91f, 0.92f, 0.93f, 1.0f), "МОЯ КОЛЛЕКЦИЯ");
    ImGui::SameLine();
    ImGui::TextDisabled(" / %u",
        static_cast<unsigned>(g_library.view_count));
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::InputTextWithHint(
            "##rom-search", "ПОИСК ПО НАЗВАНИЮ ИЛИ ПУТИ...",
            g_rom_search, sizeof(g_rom_search))) {
        (void)gx_launcher_model_set_search(&g_library, g_rom_search);
    }
    ImGui::Separator();

    if (g_scan_status == GX_ROM_SCAN_ROOT_ERROR) {
        ImGui::TextWrapped("Каталог Roms не найден: %s", kRomRoot);
        ImGui::TextDisabled("Создайте папку Roms рядом с эмулятором.");
    } else if (g_library.view_count == 0U) {
        if (g_rom_search[0] != '\0')
            ImGui::TextDisabled("По запросу ничего не найдено.");
        else if (g_library.filter == GX_LAUNCHER_FILTER_RECENT)
            ImGui::TextDisabled("Запущенные игры появятся здесь.");
        else if (g_library.filter == GX_LAUNCHER_FILTER_FAVORITES)
            ImGui::TextDisabled("Добавляйте игры в избранное кнопкой X.");
        else
            ImGui::TextDisabled("В каталоге пока нет поддерживаемых ROM.");
    } else {
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(g_library.view_count), 48.0f);
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                const std::size_t view = static_cast<std::size_t>(row);
                const std::size_t index = g_library.view_indices[view];
                const bool selected = view == g_library.selected_view;
                char label[300];
                std::snprintf(label, sizeof(label), "%s  %s",
                    g_favorites[index] ? "★" : " ",
                    g_rom_entries[index].name);
                ImGui::PushID(static_cast<int>(index));
                if (selected)
                    ImGui::PushStyleColor(ImGuiCol_Header,
                        ImVec4(0.30f, 0.24f, 0.15f, 0.95f));
                if (ImGui::Selectable(label, selected,
                        ImGuiSelectableFlags_None, ImVec2(0.0f, 40.0f)))
                    g_library.selected_view = view;
                if (selected)
                    ImGui::PopStyleColor();
                if (ImGui::IsItemFocused())
                    g_library.selected_view = view;
                if (selected)
                    ImGui::SetScrollHereY(0.5f);
                ImGui::PopID();
            }
        }
    }
    if (g_library.truncated || g_scan_result.truncated) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.95f, 0.72f, 0.35f, 1.0f),
                           "ВНИМАНИЕ: ДОСТИГНУТ ЛИМИТ БИБЛИОТЕКИ");
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::SetCursorPos(ImVec2(862.0f, 82.0f));
    ImGui::BeginChild("##library-details", ImVec2(394.0f, 566.0f), true);
    ImGui::TextColored(ImVec4(0.88f, 0.73f, 0.46f, 1.0f), "СЕЙЧАС ВЫБРАНО");
    ImGui::Separator();
    const gx_rom_entry *entry = gx_launcher_model_current(&g_library);
    if (entry != nullptr) {
        draw_selected_cover(entry);

        ImGui::Spacing();
        ImGui::TextWrapped("%s", entry->name);
        if (entry->year[0] != '\0')
            ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f),
                               "ГОД  %s", entry->year);
        if (entry->description[0] != '\0') {
            ImGui::Spacing();
            ImGui::TextWrapped("%s", entry->description);
        }
        if (entry->developer[0] != '\0')
            ImGui::TextDisabled("РАЗРАБОТЧИК  %s", entry->developer);
        if (entry->publisher[0] != '\0')
            ImGui::TextDisabled("ИЗДАТЕЛЬ  %s", entry->publisher);
        if (entry->genre[0] != '\0')
            ImGui::TextDisabled("ЖАНР  %s", entry->genre);
        ImGui::Spacing();
        ImGui::TextDisabled("%s", entry->path);
        if (entry->size_bytes >= 1024ULL * 1024ULL) {
            const unsigned long long mb =
                static_cast<unsigned long long>(entry->size_bytes /
                    (1024ULL * 1024ULL));
            const unsigned long long tenth =
                static_cast<unsigned long long>(
                    (entry->size_bytes % (1024ULL * 1024ULL)) * 10ULL /
                    (1024ULL * 1024ULL));
            ImGui::TextDisabled("РАЗМЕР  %llu.%llu МБ", mb, tenth);
        } else {
            const unsigned long long kb =
                static_cast<unsigned long long>(
                    (entry->size_bytes + 512ULL) / 1024ULL);
            ImGui::TextDisabled("РАЗМЕР  %llu КБ", kb);
        }
        ImGui::Spacing();
        if (ImGui::Button("ЗАПУСТИТЬ ИГРУ  [A]", ImVec2(-1.0f, 58.0f)))
            (void)start_selected_rom();
        if (ImGui::Button(
                g_favorites[gx_launcher_model_current_index(&g_library)]
                    ? "УБРАТЬ ИЗ ИЗБРАННОГО  [X]"
                    : "ДОБАВИТЬ В ИЗБРАННОЕ  [X]",
                ImVec2(-1.0f, 46.0f)))
            {
                (void)gx_launcher_model_toggle_favorite(&g_library);
                (void)save_launcher_state();
            }
    } else {
        ImGui::TextDisabled("Выберите игру в центральном списке.");
    }
    ImGui::Separator();
    ImGui::TextDisabled("A  ЗАПУСК   X  ИЗБРАННОЕ");
    ImGui::TextDisabled("Y  СОРТИРОВКА   START / L3+R3  НАСТРОЙКИ");
    ImGui::EndChild();
}

static const char *settings_value_text(
    const gx_settings_menu_item_view &item)
{
    if (item.value_text != nullptr && item.value_text[0] != '\0')
        return item.value_text;
    if (item.kind == GX_SETTINGS_ITEM_SUBMENU)
        return "ОТКРЫТЬ  ›";
    if (item.kind == GX_SETTINGS_ITEM_ACTION)
        return "ВЫПОЛНИТЬ  ›";
    if (!item.enabled)
        return "НЕДОСТУПНО";
    return "";
}

static void draw_authors()
{
    draw_header();
    ImGui::SetCursorPos(ImVec2(48.0f, 104.0f));
    ImGui::BeginChild("##authors-panel", ImVec2(1184.0f, 530.0f), true);
    ImGui::TextColored(ImVec4(0.88f, 0.73f, 0.46f, 1.0f),
                       "АВТОРЫ И БЛАГОДАРНОСТИ");
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::Text("Genesis Plus GX");
    ImGui::TextWrapped("Автор оригинального эмулятора — Eke-Eke; благодарность всем участникам проекта Genesis Plus GX.");
    ImGui::Spacing();
    ImGui::Text("Xbox 360 port / frontend");
    ImGui::TextWrapped("Портирование, интеграция Xbox 360 host, интерфейс NOIR / CHAMPAGNE и сборочная инфраструктура — проект Genesis Plus GX for Xbox 360 (FREEBOOT/RUS).");
    ImGui::Spacing();
    ImGui::Text("Технологии");
    ImGui::BulletText("xSDK / XenosWorks — Xbox 360 toolchain и низкоуровневый backend.");
    ImGui::BulletText("Dear ImGui — интерфейс лаунчера; автор Omar Cornut и contributors.");
    ImGui::BulletText("Libretro — API интеграции эмуляторного ядра.");
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextDisabled("Сторонние компоненты сохраняют собственные лицензии и авторские права.");
    ImGui::TextDisabled("Версия сборки и контрольные суммы указаны в BUILD_MANIFEST.txt.");
    ImGui::EndChild();
}

static void draw_exit_confirmation()
{
    if (!g_exit_confirmation)
        return;
    ImGui::OpenPopup("ВЫХОД ИЗ ЭМУЛЯТОРА");
    ImGui::SetNextWindowSize(ImVec2(480.0f, 190.0f));
    if (ImGui::BeginPopupModal("ВЫХОД ИЗ ЭМУЛЯТОРА", nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextWrapped("Закрыть Genesis Plus GX и вернуться в оболочку Xbox 360?");
        ImGui::Spacing();
        if (ImGui::Button("ВЫЙТИ", ImVec2(210.0f, 48.0f))) {
            (void)save_settings(false);
            (void)save_launcher_state();
            g_quit = true;
            g_exit_confirmation = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("ОТМЕНА", ImVec2(210.0f, 48.0f))) {
            g_exit_confirmation = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

static void draw_settings()
{
    draw_header();
    ImGui::SetCursorPos(ImVec2(24.0f, 86.0f));
    ImGui::BeginChild("##settings-shell", ImVec2(1232.0f, 570.0f), true);

    const gx_settings_page_id page =
        gx_settings_menu_current_page(&g_settings_menu);
    const std::size_t count = gx_settings_menu_item_count(&g_settings_menu);
    const std::size_t selected =
        gx_settings_menu_selected_index(&g_settings_menu);
    gx_settings_menu_item_view selected_item = {};
    const bool has_selected =
        count > 0U &&
        gx_settings_menu_get_item(&g_settings_menu, selected, &selected_item);

    ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f),
                       "НАСТРОЙКИ  /  %s",
                       gx_settings_menu_page_title(page));
    ImGui::Separator();

    ImGui::BeginChild("##settings-list", ImVec2(680.0f, 454.0f), true);
    for (std::size_t i = 0U; i < count; ++i) {
        gx_settings_menu_item_view item = {};
        if (!gx_settings_menu_get_item(&g_settings_menu, i, &item))
            continue;

        if (item.kind == GX_SETTINGS_ITEM_SEPARATOR) {
            ImGui::Separator();
            continue;
        }

        char row[512];
        const char *value = settings_value_text(item);
        std::snprintf(row, sizeof(row), "%s%s%s",
                      item.label != nullptr ? item.label : "Параметр",
                      value[0] != '\0' ? "     " : "",
                      value);
        ImGui::PushID(static_cast<int>(i));
        if (!item.enabled)
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.48f);
        ImGui::Selectable(row, i == selected,
                          0,
                          ImVec2(0.0f, 48.0f));
        if (i == selected)
            ImGui::SetScrollHereY(0.5f);
        if (!item.enabled)
            ImGui::PopStyleVar();
        ImGui::PopID();
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##settings-description", ImVec2(514.0f, 454.0f), true);
    ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f), "ОПИСАНИЕ");
    ImGui::Separator();
    if (has_selected) {
        ImGui::TextWrapped("%s",
            selected_item.label != nullptr ? selected_item.label : "");
        ImGui::Spacing();
        if (selected_item.value_text != nullptr &&
            selected_item.value_text[0] != '\0') {
            ImGui::TextColored(ImVec4(0.91f, 0.78f, 0.54f, 1.0f),
                               "%s", selected_item.value_text);
            ImGui::Spacing();
        }
        if (selected_item.help != nullptr)
            ImGui::TextWrapped("%s", selected_item.help);
        if (!selected_item.enabled) {
            ImGui::Spacing();
            ImGui::TextDisabled("Этот параметр недоступен в текущем режиме.");
        }
    } else {
        ImGui::TextDisabled("В этом разделе пока нет доступных параметров.");
    }

    ImGui::Separator();
    if (gx_settings_menu_confirmation_pending(&g_settings_menu)) {
        ImGui::TextColored(ImVec4(0.95f, 0.72f, 0.35f, 1.0f),
                           "%s",
                           gx_settings_menu_confirmation_title(&g_settings_menu));
        ImGui::TextWrapped("%s",
            gx_settings_menu_confirmation_message(&g_settings_menu));
        ImGui::TextDisabled("A — подтвердить    B — отменить");
    } else if (g_settings_saved_notice) {
        ImGui::TextDisabled("Настройки сохранены.");
    } else {
        ImGui::TextDisabled(
            "Изменения применяются сразу и сохраняются при выходе из настроек.");
    }
    ImGui::EndChild();

    ImGui::Separator();
    ImGui::TextDisabled(
        "Стики / крестовина — выбор и изменение    A — открыть/применить    B — назад    START / L3+R3 — игры");
    ImGui::EndChild();
}

static void draw_game()
{
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(static_cast<float>(g_width),
                                    static_cast<float>(g_height)));
    ImGui::Begin("##game-view", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav);

    if (g_video.has_frame()) {
        gx_video_settings default_settings;
        const gx_video_settings *video_settings =
            gx_libretro_host_get_video_settings(&g_host);
        gx_video_viewport viewport;

        if (video_settings == nullptr) {
            gx_video_settings_init(&default_settings);
            video_settings = &default_settings;
        }

        /* Use the tested 64-bit viewport policy; preserve aspect and center it. */
        if (gx_video_settings_compute_viewport(
                video_settings, g_width, g_height, &viewport)) {
            g_video.draw_game_image(
                static_cast<float>(viewport.x),
                static_cast<float>(viewport.y),
                static_cast<float>(viewport.width),
                static_cast<float>(viewport.height),
                video_settings->smoothing_enabled);
        }
    }

    if (gx_libretro_host_quick_menu_open(&g_host)) {
        ImGui::SetNextWindowPos(ImVec2(
            static_cast<float>(g_width) * 0.5f - 230.0f,
            static_cast<float>(g_height) * 0.5f - 175.0f));
        ImGui::SetNextWindowSize(ImVec2(460.0f, 350.0f));
        ImGui::Begin("БЫСТРОЕ МЕНЮ", nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings);
        ImGui::TextDisabled("ИГРА ПРИОСТАНОВЛЕНА");
        ImGui::Separator();
        if (ImGui::Button("ПРОДОЛЖИТЬ", ImVec2(-1.0f, 58.0f)))
            (void)gx_libretro_host_resume_game(&g_host);
        if (ImGui::Button("ПЕРЕЗАПУСТИТЬ", ImVec2(-1.0f, 48.0f)))
            g_reset_confirmation = true;
        if (g_reset_confirmation) {
            ImGui::TextWrapped("Перезапустить текущую игру?");
            if (ImGui::Button("ПОДТВЕРДИТЬ", ImVec2(180.0f, 40.0f))) {
                (void)gx_libretro_host_reset(&g_host);
                g_reset_confirmation = false;
            }
            ImGui::SameLine();
            if (ImGui::Button("ОТМЕНА", ImVec2(120.0f, 40.0f)))
                g_reset_confirmation = false;
        }
        if (ImGui::Button("В БИБЛИОТЕКУ", ImVec2(-1.0f, 42.0f))) {
            gx_libretro_host_unload_game(&g_host);
            g_settings_page = false;
        }
        ImGui::End();
    }
    ImGui::End();
}

static void shutdown_runtime()
{
    (void)save_settings(false);
    (void)save_launcher_state();
    if (g_core_ready) {
        gx_libretro_host_deinit(&g_host);
        g_core_ready = false;
    }
    if (g_audio_ready) {
        g_audio.shutdown();
        g_audio_ready = false;
    }
    if (g_imgui_backend_ready) {
        ImGui_ImplXsdk_Shutdown();
        g_imgui_backend_ready = false;
    }
    if (g_imgui_context_ready) {
        ImGui::DestroyContext();
        g_imgui_context_ready = false;
    }
    if (g_cover_texture_allocated) {
        if (xsdk_gpu_fence_done(g_cover_fence))
            xsdk_texture_free(&g_cover_texture);
        g_cover_texture_allocated = false;
    }
    if (g_video_ready) {
        g_video.shutdown();
        g_video_ready = false;
    }
    if (g_present_ready) {
        xsdk_present_close();
        g_present_ready = false;
    }
    if (g_gpu_ready) {
        xsdk_gpu_close();
        g_gpu_ready = false;
    }
}

} // namespace

int main()
{
    xsdk_splash_show(1000U);

    if (!NT_SUCCESS(xsdk_gpu_open()))
        return 1;
    g_gpu_ready = true;

    if (!NT_SUCCESS(xsdk_present_open(
            XSDK_DISPLAY_720P, 2U, 1U, &g_width, &g_height))) {
        shutdown_runtime();
        return 1;
    }
    g_present_ready = true;

    if (!g_video.init()) {
        shutdown_runtime();
        return 1;
    }
    g_video_ready = true;

    if (!g_audio.init()) {
        shutdown_runtime();
        return 1;
    }
    g_audio_ready = true;

    ImGui::CreateContext();
    g_imgui_context_ready = true;
    setup_style();
    if (!ImGui_ImplXsdk_Init()) {
        shutdown_runtime();
        return 1;
    }
    g_imgui_backend_ready = true;

    if (!setup_core()) {
        shutdown_runtime();
        return 1;
    }
    g_core_ready = true;

    load_settings();
    gx_settings_menu_init(&g_settings_menu, &g_host,
                          settings_changed, nullptr);
    apply_video_shader_profile();
    (void)gx_settings_menu_show(&g_settings_menu);
    scan_rom_library();

    while (!g_quit) {
        (void)gx_libretro_host_poll_input(&g_host);
        if (gx_libretro_host_is_loaded(&g_host)) {
            gx_quick_menu_event ignored = GX_QUICK_MENU_EVENT_NONE;
            (void)gx_libretro_host_run_frame(&g_host, &ignored);
        }

        (void)g_video.upload_pending();

        if (g_settings_page)
            ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
        else
            ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

        if (g_host.input.sampled)
            ImGui_ImplXsdk_ProcessGamepad(&g_host.input.physical[0].gamepad);

        if (!gx_libretro_host_is_loaded(&g_host))
            process_launcher_input();

        apply_menu_style();
        ImGui_ImplXsdk_NewFrame(g_width, g_height);
        ImGui::NewFrame();
        if (gx_libretro_host_is_loaded(&g_host))
            draw_game();
        else if (g_settings_page)
            draw_settings();
        else if (g_achievements_page)
            draw_achievements();
        else if (g_authors_page)
            draw_authors();
        else
            draw_game_library();
        draw_exit_confirmation();
        ImGui::Render();

        uint32_t backbuffer = 0U;
        if (NT_SUCCESS(xsdk_present_begin(&backbuffer, 100U)) &&
            backbuffer != 0U) {
            xsdk_gpu_set_target(g_width, g_height);
            if (gx_libretro_host_is_loaded(&g_host))
                (void)g_video.render_shader_pass(
                    static_cast<float>(g_width),
                    static_cast<float>(g_height));
            ImGui_ImplXsdk_RenderDrawData(ImGui::GetDrawData());
            xsdk_gpu_resolve(backbuffer, g_width, g_height, 0xFF080B12U);
            xsdk_present_end();
            if (gx_libretro_host_is_loaded(&g_host))
                g_video.mark_current_texture_used();
            if (g_cover_drawn) {
                g_cover_fence = xsdk_gpu_fence();
                g_cover_drawn = false;
            }
        }

        gx_libretro_host_end_frontend_frame(&g_host);
    }

    shutdown_runtime();
    return 0;
}
