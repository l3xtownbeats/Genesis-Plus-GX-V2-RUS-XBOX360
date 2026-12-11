#include <cstdio>
#include <cstring>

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

extern "C" {
#include "libretro_host.h"
#include "libretro_static_core_bindings.h"
#include "launcher_model.h"
#include "rom_catalog.h"
}

namespace {

constexpr unsigned kDisplayWidth = 1280U;
constexpr unsigned kDisplayHeight = 720U;
constexpr std::size_t kMaxRoms = 512U;
constexpr const char *kRomRoot = "game:/Roms";
constexpr const char *kSystemRoot = "game:/system";
constexpr const char *kSaveRoot = "game:/saves";
constexpr const char *kSettingsPath = "game:/settings.cfg";

static gx_libretro_host g_host;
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
static bool g_persistence_ready = false;
static bool g_settings_saved_notice = false;
static bool g_library_ready = false;
static bool g_quit = false;
static bool g_settings_page = false;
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
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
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

static void scan_rom_library()
{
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
    return true;
}

static void process_launcher_input()
{
    const INPUT_STATE &physical = g_host.input.physical[0];
    const uint16_t buttons = physical.gamepad.buttons;
    const uint16_t pressed =
        static_cast<uint16_t>(buttons & ~g_previous_buttons);

    if (pressed & INPUT_GAMEPAD_LEFT_SHOULDER) {
        const bool leaving_settings = g_settings_page;
        g_settings_page = !g_settings_page;
        if (leaving_settings)
            (void)save_settings(false);
    }

    if (pressed & INPUT_GAMEPAD_BACK) {
        (void)save_settings(false);
        if (g_settings_page)
            g_settings_page = false;
        else
            g_quit = true;
    }

    /* ImGui owns D-pad navigation and A-button activation for the UI. */
    g_previous_buttons = buttons;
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
    }
    ImGui::SameLine();
    if (ImGui::Button("НАСТРОЙКИ", ImVec2(170.0f, 42.0f)))
        g_settings_page = true;
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 230.0f);
    ImGui::TextDisabled("НАЙДЕНО: %u",
        static_cast<unsigned>(g_scan_result.count));
    ImGui::Separator();
}

static void draw_game_library()
{
    draw_header();
    ImGui::SetCursorPos(ImVec2(24.0f, 88.0f));
    ImGui::BeginChild("##library-filter", ImVec2(235.0f, 560.0f), true);
    ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f), "БИБЛИОТЕКА");
    ImGui::Separator();
    if (ImGui::Button("ВСЕ ИГРЫ", ImVec2(-1.0f, 42.0f)))
        (void)gx_launcher_model_set_filter(&g_library, GX_LAUNCHER_FILTER_ALL);
    if (ImGui::Button("НЕДАВНИЕ", ImVec2(-1.0f, 42.0f)))
        (void)gx_launcher_model_set_filter(&g_library, GX_LAUNCHER_FILTER_RECENT);
    if (ImGui::Button("ИЗБРАННОЕ", ImVec2(-1.0f, 42.0f)))
        (void)gx_launcher_model_set_filter(&g_library, GX_LAUNCHER_FILTER_FAVORITES);
    ImGui::Separator();
    if (ImGui::Button("СМЕНИТЬ СОРТИРОВКУ", ImVec2(-1.0f, 42.0f))) {
        const unsigned next =
            (static_cast<unsigned>(g_library.sort) + 1U) % 4U;
        (void)gx_launcher_model_set_sort(
            &g_library, static_cast<gx_launcher_sort>(next));
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::SetCursorPos(ImVec2(278.0f, 88.0f));
    ImGui::BeginChild("##library-games", ImVec2(560.0f, 560.0f), true);
    ImGui::Text("ИГРЫ");
    ImGui::Separator();
    if (g_scan_status == GX_ROM_SCAN_ROOT_ERROR) {
        ImGui::TextWrapped("Каталог Roms не найден: %s", kRomRoot);
    } else if (g_library.view_count == 0U) {
        ImGui::TextDisabled("В выбранной категории пока нет игр.");
    } else {
        /* Clip the ROM list: only visible rows are submitted to ImGui each frame. */
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(g_library.view_count), 42.0f);
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                const std::size_t i = static_cast<std::size_t>(row);
                const std::size_t index = g_library.view_indices[i];
                const bool selected = i == g_library.selected_view;
                char label[300];
                std::snprintf(label, sizeof(label), "%s%s",
                              g_favorites[index] ? "★  " : "",
                              g_rom_entries[index].name);
                ImGui::PushID(static_cast<int>(index));
                if (ImGui::Selectable(label, selected,
                                      ImGuiSelectableFlags_None,
                                      ImVec2(0.0f, 38.0f))) {
                    /* Selection and launch are separate, deliberate actions. */
                    g_library.selected_view = i;
                }
                if (selected)
                    ImGui::SetItemDefaultFocus();
                if (ImGui::IsItemFocused())
                    g_library.selected_view = i;
                ImGui::PopID();
            }
        }
    }
    if (g_library.truncated || g_scan_result.truncated)
        ImGui::TextColored(ImVec4(0.95f, 0.72f, 0.35f, 1.0f),
                           "Список ограничен. Увеличьте лимит.");
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::SetCursorPos(ImVec2(850.0f, 88.0f));
    ImGui::BeginChild("##library-details", ImVec2(382.0f, 560.0f), true);
    ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f), "ВЫБРАННАЯ ИГРА");
    ImGui::Separator();
    const gx_rom_entry *entry = gx_launcher_model_current(&g_library);
    if (entry != nullptr) {
        ImGui::Dummy(ImVec2(0.0f, 30.0f));
        ImGui::TextWrapped("%s", entry->name);
        ImGui::Spacing();
        ImGui::TextDisabled("%s", entry->path);
        ImGui::TextDisabled("Размер: %llu байт",
            static_cast<unsigned long long>(entry->size_bytes));
        ImGui::Dummy(ImVec2(0.0f, 48.0f));
        if (ImGui::Button("ЗАПУСТИТЬ ИГРУ", ImVec2(-1.0f, 58.0f)))
            (void)start_selected_rom();
        if (ImGui::Button("ИЗБРАННОЕ [X]", ImVec2(-1.0f, 42.0f)))
            (void)gx_launcher_model_toggle_favorite(&g_library);
    } else {
        ImGui::TextDisabled("Выберите игру в списке.");
    }
    ImGui::EndChild();
}

static void draw_settings()
{
    draw_header();
    ImGui::SetCursorPos(ImVec2(28.0f, 90.0f));
    ImGui::BeginChild("##settings-content", ImVec2(1220.0f, 550.0f), true);
    ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f), "НАСТРОЙКИ ЭМУЛЯТОРА");
    ImGui::Separator();

    const gx_video_settings *video_settings =
        gx_libretro_host_get_video_settings(&g_host);
    if (video_settings != nullptr) {
        ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f), "ЭКРАН");
        const char *aspect_label =
            gx_video_settings_aspect_label(video_settings->aspect);
        if (ImGui::BeginCombo("Соотношение сторон",
                              aspect_label != nullptr ? aspect_label : "—")) {
            const bool aspect_4_3 =
                video_settings->aspect == GX_VIDEO_ASPECT_4_3;
            if (ImGui::Selectable("4:3 — оригинальный формат", aspect_4_3)) {
                if (gx_libretro_host_set_video_aspect(
                        &g_host, GX_VIDEO_ASPECT_4_3))
                    mark_settings_dirty();
            }
            if (aspect_4_3)
                ImGui::SetItemDefaultFocus();

            const bool aspect_16_9 =
                video_settings->aspect == GX_VIDEO_ASPECT_16_9;
            if (ImGui::Selectable("16:9 — широкий экран", aspect_16_9)) {
                if (gx_libretro_host_set_video_aspect(
                        &g_host, GX_VIDEO_ASPECT_16_9))
                    mark_settings_dirty();
            }
            if (aspect_16_9)
                ImGui::SetItemDefaultFocus();
            ImGui::EndCombo();
        }

        bool smoothing = video_settings->smoothing_enabled;
        if (ImGui::Checkbox("Сглаживание (Linear)", &smoothing)) {
            if (gx_libretro_host_set_video_smoothing(&g_host, smoothing))
                mark_settings_dirty();
        }

        ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f), "УПРАВЛЕНИЕ");
        int deadzone = static_cast<int>(
            gx_libretro_host_get_stick_deadzone(&g_host));
        if (ImGui::SliderInt("Мёртвая зона стиков", &deadzone, 0, 50, "%d%%")) {
            if (gx_libretro_host_set_stick_deadzone(
                    &g_host, static_cast<unsigned>(deadzone)))
                mark_settings_dirty();
        }
        ImGui::Separator();
    }

    const gx_libretro_core_options_adapter *adapter =
        gx_libretro_host_get_options(&g_host);
    if (adapter == nullptr || gx_libretro_core_options_count(adapter) == 0U) {
        ImGui::TextDisabled("Ядро не передало параметры.");
    } else {
        for (std::size_t i = 0U; i < gx_libretro_core_options_count(adapter); ++i) {
            const gx_core_setting_source *source =
                gx_core_settings_get_source(&adapter->model, i);
            if (source == nullptr || source->key == nullptr)
                continue;

            const char *current =
                gx_core_settings_get_value_label(&adapter->model, i);
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::BeginCombo(source->label != nullptr ? source->label : source->key,
                                  current != nullptr ? current : "—")) {
                for (std::size_t value = 0U; value < source->value_count; ++value) {
                    const char *value_text =
                        source->value_labels != nullptr &&
                        source->value_labels[value] != nullptr
                            ? source->value_labels[value]
                            : source->values[value];
                    const bool selected =
                        adapter->states[i].selected_value == value;
                    if (ImGui::Selectable(value_text, selected)) {
                        if (gx_libretro_host_set_option(
                                &g_host, source->key, source->values[value]) ==
                            GX_CORE_SETTINGS_OK)
                            mark_settings_dirty();
                    }
                    if (selected)
                        ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            if (source->description != nullptr &&
                source->description[0] != '\0')
                ImGui::TextDisabled("%s", source->description);
            ImGui::Separator();
            ImGui::PopID();
        }
    }

    ImGui::Separator();
    if (ImGui::Button("СОХРАНИТЬ НАСТРОЙКИ", ImVec2(280.0f, 48.0f)))
        (void)save_settings(true);
    if (g_settings_saved_notice) {
        ImGui::SameLine();
        ImGui::TextDisabled("Сохранено");
    }
    ImGui::TextDisabled("Крестовина — навигация    A — выбор    LB — игры");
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
        const float bound_w = static_cast<float>(g_width) - 80.0f;
        const float bound_h = static_cast<float>(g_height) - 80.0f;
        const gx_video_settings *video_settings =
            gx_libretro_host_get_video_settings(&g_host);
        const float aspect =
            video_settings != nullptr &&
            video_settings->aspect == GX_VIDEO_ASPECT_16_9
                ? (16.0f / 9.0f)
                : (4.0f / 3.0f);
        const bool smoothing_enabled =
            video_settings != nullptr && video_settings->smoothing_enabled;
        float draw_w = bound_w;
        float draw_h = draw_w / aspect;
        if (draw_h > bound_h) {
            draw_h = bound_h;
            draw_w = draw_h * aspect;
        }
        g_video.draw_game_image(
            (static_cast<float>(g_width) - draw_w) * 0.5f,
            (static_cast<float>(g_height) - draw_h) * 0.5f,
            draw_w, draw_h, smoothing_enabled);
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
    scan_rom_library();

    while (!g_quit) {
        (void)gx_libretro_host_poll_input(&g_host);
        if (gx_libretro_host_is_loaded(&g_host)) {
            gx_quick_menu_event ignored = GX_QUICK_MENU_EVENT_NONE;
            (void)gx_libretro_host_run_frame(&g_host, &ignored);
        }

        (void)g_video.upload_pending();

        if (g_host.input.sampled)
            ImGui_ImplXsdk_ProcessGamepad(&g_host.input.physical[0].gamepad);

        if (!gx_libretro_host_is_loaded(&g_host))
            process_launcher_input();

        ImGui_ImplXsdk_NewFrame(g_width, g_height);
        ImGui::NewFrame();
        if (gx_libretro_host_is_loaded(&g_host))
            draw_game();
        else if (g_settings_page)
            draw_settings();
        else
            draw_game_library();
        ImGui::Render();

        uint32_t backbuffer = 0U;
        if (NT_SUCCESS(xsdk_present_begin(&backbuffer, 100U)) &&
            backbuffer != 0U) {
            xsdk_gpu_set_target(g_width, g_height);
            ImGui_ImplXsdk_RenderDrawData(ImGui::GetDrawData());
            xsdk_gpu_resolve(backbuffer, g_width, g_height, 0xFF080B12U);
            xsdk_present_end();
            if (gx_libretro_host_is_loaded(&g_host))
                g_video.mark_current_texture_used();
        }

        gx_libretro_host_end_frontend_frame(&g_host);
    }

    shutdown_runtime();
    return 0;
}
