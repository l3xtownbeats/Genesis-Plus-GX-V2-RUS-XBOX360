#include "settings_menu.h"

#include <string.h>

static const char *const gx_aspect_values[] = { "4:3", "16:9" };
static const char *const gx_aspect_labels[] = {
    "4:3 — Original",
    "16:9 — Widescreen"
};

typedef struct gx_static_menu_item {
    gx_settings_item_kind kind;
    const char *id;
    const char *label;
    const char *help;
    gx_settings_page_id submenu;
} gx_static_menu_item;

static const gx_static_menu_item gx_root_items[] = {
    { GX_SETTINGS_ITEM_SUBMENU, "settings.display", "Display",
      "Screen format, 4:3 / 16:9 and viewport.", GX_SETTINGS_PAGE_DISPLAY },
    { GX_SETTINGS_ITEM_SUBMENU, "settings.graphics", "Graphics",
      "Texture filtering, image sharpness and core video options.", GX_SETTINGS_PAGE_GRAPHICS },
    { GX_SETTINGS_ITEM_SUBMENU, "settings.colour", "Colour",
      "Colour controls supplied by the active core and renderer.", GX_SETTINGS_PAGE_COLOUR },
    { GX_SETTINGS_ITEM_SUBMENU, "settings.audio", "Audio",
      "Audio output and channel options supplied by the core.", GX_SETTINGS_PAGE_AUDIO },
    { GX_SETTINGS_ITEM_SUBMENU, "settings.controls", "Controls",
      "Player 1 / Player 2 input and supported core input options.", GX_SETTINGS_PAGE_CONTROLS },
    { GX_SETTINGS_ITEM_SUBMENU, "settings.game_saves", "Game & Saves",
      "Console region, emulated hardware and compatibility options.", GX_SETTINGS_PAGE_GAME_SAVES },
    { GX_SETTINGS_ITEM_SUBMENU, "settings.system", "System",
      "Restore defaults and system-level options.", GX_SETTINGS_PAGE_SYSTEM }
};

static const gx_static_menu_item gx_display_items[] = {
    { GX_SETTINGS_ITEM_CHOICE, "display.aspect", "Aspect Ratio",
      "4:3 preserves the classic Genesis picture shape. 16:9 fills the wide screen and stretches a standard 4:3 frame.",
      GX_SETTINGS_PAGE_ROOT }
};

static const gx_static_menu_item gx_graphics_items[] = {
    { GX_SETTINGS_ITEM_TOGGLE, "graphics.smoothing", "Texture Smoothing",
      "Off uses Point/Nearest for crisp pixels. On uses the Xbox 360 D3D Linear/Bilinear sampler to soften scaling.",
      GX_SETTINGS_PAGE_ROOT },
    { GX_SETTINGS_ITEM_LABEL, "graphics.quality", "Image Quality",
      "The active filtering mode. The game image is filtered separately from menu text.",
      GX_SETTINGS_PAGE_ROOT }
};

static const gx_static_menu_item gx_colour_items[] = {
    { GX_SETTINGS_ITEM_LABEL, "colour.status", "Colour Controls",
      "No independent colour-correction controls are exposed by the current Genesis Plus GX host yet.",
      GX_SETTINGS_PAGE_ROOT }
};

static const gx_static_menu_item gx_audio_items[] = {
    { GX_SETTINGS_ITEM_LABEL, "audio.info", "Core Audio Options",
      "Options supplied by Genesis Plus GX appear below when the core exposes them.",
      GX_SETTINGS_PAGE_ROOT }
};

static const gx_static_menu_item gx_control_items[] = {
    { GX_SETTINGS_ITEM_LABEL, "controls.p1", "Player 1",
      "Xbox controller slot 0 is mapped to libretro player port 1.",
      GX_SETTINGS_PAGE_ROOT },
    { GX_SETTINGS_ITEM_LABEL, "controls.p2", "Player 2",
      "Xbox controller slot 1 is mapped to libretro player port 2.",
      GX_SETTINGS_PAGE_ROOT },
    { GX_SETTINGS_ITEM_SLIDER, "controls.deadzone", "Stick Deadzone",
      "Ignore small accidental stick movements. The same deadzone is applied independently to both controllers.",
      GX_SETTINGS_PAGE_ROOT }
};

static const gx_static_menu_item gx_game_items[] = {
    { GX_SETTINGS_ITEM_LABEL, "game.core_options", "Core Options",
      "Region, emulated console and compatibility options supplied by the core appear below.",
      GX_SETTINGS_PAGE_ROOT }
};

static const gx_static_menu_item gx_system_items[] = {
    { GX_SETTINGS_ITEM_ACTION, "system.video_defaults", "Restore Video Defaults",
      "Restore 4:3 output and disable texture smoothing (Point/Nearest).",
      GX_SETTINGS_PAGE_ROOT },
    { GX_SETTINGS_ITEM_ACTION, "system.core_defaults", "Reset Core Options",
      "Restore every Genesis Plus GX core option to its documented default.",
      GX_SETTINGS_PAGE_ROOT },
    { GX_SETTINGS_ITEM_LABEL, "system.apply", "Apply Behaviour",
      "Supported changes are applied to the live host state; the application can persist them through its config store.",
      GX_SETTINGS_PAGE_ROOT }
};

static const char *gx_page_title(gx_settings_page_id page)
{
    switch (page) {
    case GX_SETTINGS_PAGE_ROOT: return "Settings";
    case GX_SETTINGS_PAGE_DISPLAY: return "Display";
    case GX_SETTINGS_PAGE_GRAPHICS: return "Graphics";
    case GX_SETTINGS_PAGE_COLOUR: return "Colour";
    case GX_SETTINGS_PAGE_AUDIO: return "Audio";
    case GX_SETTINGS_PAGE_CONTROLS: return "Controls";
    case GX_SETTINGS_PAGE_GAME_SAVES: return "Game & Saves";
    case GX_SETTINGS_PAGE_SYSTEM: return "System";
    default: return "Settings";
    }
}

const char *gx_settings_menu_page_title(gx_settings_page_id page)
{
    return gx_page_title(page);
}

static const gx_static_menu_item *gx_static_items(
    gx_settings_page_id page, size_t *count)
{
    if (count == NULL)
        return NULL;

    switch (page) {
    case GX_SETTINGS_PAGE_ROOT:
        *count = sizeof(gx_root_items) / sizeof(gx_root_items[0]);
        return gx_root_items;
    case GX_SETTINGS_PAGE_DISPLAY:
        *count = sizeof(gx_display_items) / sizeof(gx_display_items[0]);
        return gx_display_items;
    case GX_SETTINGS_PAGE_GRAPHICS:
        *count = sizeof(gx_graphics_items) / sizeof(gx_graphics_items[0]);
        return gx_graphics_items;
    case GX_SETTINGS_PAGE_COLOUR:
        *count = sizeof(gx_colour_items) / sizeof(gx_colour_items[0]);
        return gx_colour_items;
    case GX_SETTINGS_PAGE_AUDIO:
        *count = sizeof(gx_audio_items) / sizeof(gx_audio_items[0]);
        return gx_audio_items;
    case GX_SETTINGS_PAGE_CONTROLS:
        *count = sizeof(gx_control_items) / sizeof(gx_control_items[0]);
        return gx_control_items;
    case GX_SETTINGS_PAGE_GAME_SAVES:
        *count = sizeof(gx_game_items) / sizeof(gx_game_items[0]);
        return gx_game_items;
    case GX_SETTINGS_PAGE_SYSTEM:
        *count = sizeof(gx_system_items) / sizeof(gx_system_items[0]);
        return gx_system_items;
    default:
        *count = 0U;
        return NULL;
    }
}

static bool gx_has_core_options(const gx_settings_menu *menu)
{
    return menu != NULL && menu->host != NULL &&
           gx_libretro_host_get_options(menu->host) != NULL;
}

static bool gx_core_option_matches_page(
    gx_settings_page_id page, const char *category)
{
    if (category == NULL)
        return false;

    switch (page) {
    case GX_SETTINGS_PAGE_DISPLAY:
        return strcmp(category, "video") == 0;
    case GX_SETTINGS_PAGE_AUDIO:
        return strcmp(category, "audio") == 0 ||
               strcmp(category, "channel_volume") == 0;
    case GX_SETTINGS_PAGE_CONTROLS:
        return strcmp(category, "input") == 0;
    case GX_SETTINGS_PAGE_GAME_SAVES:
        return strcmp(category, "system") == 0 ||
               strcmp(category, "hacks") == 0;
    default:
        return false;
    }
}

static size_t gx_core_option_count_for_page(const gx_settings_menu *menu,
                                            gx_settings_page_id page)
{
    const gx_libretro_core_options_adapter *adapter;
    size_t i;
    size_t count = 0U;

    if (!gx_has_core_options(menu))
        return 0U;

    adapter = gx_libretro_host_get_options(menu->host);
    for (i = 0U; i < gx_libretro_core_options_count(adapter); ++i) {
        const gx_core_setting_source *source = &adapter->sources[i];
        if (gx_core_option_matches_page(page, source->category))
            ++count;
    }

    return count;
}

void gx_settings_menu_init(gx_settings_menu *menu,
                           gx_libretro_host *host,
                           gx_settings_menu_changed_fn on_changed,
                           void *changed_context)
{
    if (menu == NULL)
        return;

    memset(menu, 0, sizeof(*menu));
    menu->host = host;
    menu->on_changed = on_changed;
    menu->changed_context = changed_context;
}

bool gx_settings_menu_show(gx_settings_menu *menu)
{
    if (menu == NULL)
        return false;

    menu->depth = 1U;
    menu->pages[0] = GX_SETTINGS_PAGE_ROOT;
    menu->selections[0] = 0U;
    return true;
}

bool gx_settings_menu_is_open(const gx_settings_menu *menu)
{
    return menu != NULL && menu->depth > 0U;
}

gx_settings_page_id gx_settings_menu_current_page(const gx_settings_menu *menu)
{
    if (!gx_settings_menu_is_open(menu))
        return GX_SETTINGS_PAGE_ROOT;

    return menu->pages[menu->depth - 1U];
}

size_t gx_settings_menu_depth(const gx_settings_menu *menu)
{
    return menu != NULL ? menu->depth : 0U;
}

size_t gx_settings_menu_selected_index(const gx_settings_menu *menu)
{
    if (!gx_settings_menu_is_open(menu))
        return 0U;

    return menu->selections[menu->depth - 1U];
}

size_t gx_settings_menu_item_count(const gx_settings_menu *menu)
{
    gx_settings_page_id page;
    size_t static_count = 0U;

    if (!gx_settings_menu_is_open(menu))
        return 0U;

    page = gx_settings_menu_current_page(menu);
    (void)gx_static_items(page, &static_count);
    return static_count + gx_core_option_count_for_page(menu, page);
}

static bool gx_host_ready(const gx_settings_menu *menu)
{
    return menu != NULL && menu->host != NULL && menu->host->initialized;
}

bool gx_settings_menu_get_item(const gx_settings_menu *menu,
                               size_t index,
                               gx_settings_menu_item_view *item)
{
    gx_settings_page_id page;
    const gx_static_menu_item *items;
    size_t static_count = 0U;

    if (item == NULL || !gx_settings_menu_is_open(menu))
        return false;

    memset(item, 0, sizeof(*item));
    item->enabled = true;
    item->step = 1;
    item->submenu_page = GX_SETTINGS_PAGE_ROOT;

    page = gx_settings_menu_current_page(menu);
    items = gx_static_items(page, &static_count);

    if (index < static_count) {
        const gx_static_menu_item *source = &items[index];
        item->kind = source->kind;
        item->id = source->id;
        item->label = source->label;
        item->help = source->help;
        item->submenu_page = source->submenu;
        item->enabled = true;

        if (source->kind == GX_SETTINGS_ITEM_SUBMENU)
            return true;

        if (strcmp(source->id, "display.aspect") == 0) {
            const gx_video_settings *video =
                gx_host_ready(menu)
                    ? gx_libretro_host_get_video_settings(menu->host)
                    : NULL;
            item->choice_values = gx_aspect_values;
            item->choice_labels = gx_aspect_labels;
            item->choice_count = 2U;
            item->value = video != NULL ? (int)video->aspect : 0;
            item->value_text = gx_aspect_labels[item->value == 1 ? 1 : 0];
            item->enabled = video != NULL;
            return true;
        }

        if (strcmp(source->id, "graphics.smoothing") == 0) {
            const gx_video_settings *video =
                gx_host_ready(menu)
                    ? gx_libretro_host_get_video_settings(menu->host)
                    : NULL;
            item->value = video != NULL && video->smoothing_enabled ? 1 : 0;
            item->value_text = item->value
                ? "ON — Linear / Original Smooth"
                : "OFF — Point / Pixel Sharp";
            item->enabled = video != NULL;
            return true;
        }

        if (strcmp(source->id, "graphics.quality") == 0) {
            const gx_video_settings *video =
                gx_host_ready(menu)
                    ? gx_libretro_host_get_video_settings(menu->host)
                    : NULL;
            item->value_text = video != NULL && video->smoothing_enabled
                ? "Original Smooth (Linear/Bilinear)"
                : "Maximum Sharpness (Point/Nearest)";
            item->enabled = video != NULL;
            return true;
        }

        if (strcmp(source->id, "controls.deadzone") == 0) {
            item->minimum = 0;
            item->maximum = 50;
            item->step = 5;
            item->suffix = "%";
            item->value = gx_host_ready(menu)
                ? (int)gx_libretro_host_get_stick_deadzone(menu->host)
                : 0;
            item->enabled = gx_host_ready(menu);
            return true;
        }

        if (strcmp(source->id, "system.video_defaults") == 0) {
            item->enabled = gx_host_ready(menu);
            return true;
        }

        if (strcmp(source->id, "system.core_defaults") == 0) {
            item->enabled = gx_has_core_options(menu);
            return true;
        }

        /* Labels remain fully visible; they are non-selectable by item kind. */
        return true;
    }

    index -= static_count;
    if (gx_has_core_options(menu)) {
        const gx_libretro_core_options_adapter *adapter =
            gx_libretro_host_get_options(menu->host);
        size_t option_index;
        size_t visible_index = 0U;

        for (option_index = 0U;
             option_index < gx_libretro_core_options_count(adapter);
             ++option_index) {
            const gx_core_setting_source *core_source =
                &adapter->sources[option_index];
            if (!gx_core_option_matches_page(page, core_source->category))
                continue;
            if (visible_index++ != index)
                continue;

            item->kind = GX_SETTINGS_ITEM_CHOICE;
            item->id = core_source->key;
            item->label = gx_libretro_core_options_get_label(adapter,
                                                              option_index);
            item->help = core_source->description;
            item->choice_values = core_source->values;
            item->choice_labels = core_source->value_labels;
            item->choice_count = core_source->value_count;
            item->value = (int)adapter->model.states[option_index].selected_value;
            item->value_text = gx_libretro_core_options_get_value_label(
                adapter, option_index);
            item->enabled = gx_host_ready(menu) && core_source->value_count > 0U;
            item->from_core = true;
            item->core_option_index = option_index;
            return true;
        }
    }

    return false;
}

static bool gx_item_selectable(const gx_settings_menu_item_view *item)
{
    return item != NULL && item->enabled &&
           item->kind != GX_SETTINGS_ITEM_LABEL &&
           item->kind != GX_SETTINGS_ITEM_SEPARATOR;
}

static void gx_select_first(gx_settings_menu *menu)
{
    size_t index;
    const size_t count = gx_settings_menu_item_count(menu);

    if (menu == NULL || menu->depth == 0U)
        return;

    for (index = 0U; index < count; ++index) {
        gx_settings_menu_item_view item;
        if (gx_settings_menu_get_item(menu, index, &item) &&
            gx_item_selectable(&item)) {
            menu->selections[menu->depth - 1U] = index;
            return;
        }
    }

    menu->selections[menu->depth - 1U] = 0U;
}

static bool gx_move_selection(gx_settings_menu *menu, int direction)
{
    size_t count;
    size_t selected;
    size_t original;
    size_t attempt;

    if (menu == NULL || menu->depth == 0U)
        return false;

    count = gx_settings_menu_item_count(menu);
    if (count == 0U)
        return false;

    selected = menu->selections[menu->depth - 1U];
    original = selected;
    for (attempt = 0U; attempt < count; ++attempt) {
        gx_settings_menu_item_view item;
        if (direction > 0)
            selected = (selected + 1U) % count;
        else
            selected = selected == 0U ? count - 1U : selected - 1U;

        if (selected == original)
            return false;

        if (gx_settings_menu_get_item(menu, selected, &item) &&
            gx_item_selectable(&item)) {
            menu->selections[menu->depth - 1U] = selected;
            return true;
        }
    }

    return false;
}

static void gx_mark_changed(gx_settings_menu *menu)
{
    menu->values_changed = true;
    if (menu->on_changed != NULL)
        menu->on_changed(menu->changed_context);
}

static gx_settings_menu_result gx_adjust_item(gx_settings_menu *menu,
                                               size_t index,
                                               int direction)
{
    gx_settings_menu_item_view item;

    if (!gx_settings_menu_get_item(menu, index, &item) ||
        !gx_item_selectable(&item))
        return GX_SETTINGS_MENU_NO_CHANGE;

    if (item.from_core) {
        if (gx_libretro_host_cycle_option(menu->host,
                                           item.core_option_index,
                                           direction) == GX_CORE_SETTINGS_OK) {
            gx_mark_changed(menu);
            return GX_SETTINGS_MENU_VALUE_CHANGED;
        }
        return GX_SETTINGS_MENU_NO_CHANGE;
    }

    if (strcmp(item.id, "display.aspect") == 0) {
        const int next = (item.value + (direction >= 0 ? 1 : 1)) % 2;
        if (gx_libretro_host_set_video_aspect(
                menu->host, next == 0 ? GX_VIDEO_ASPECT_4_3
                                      : GX_VIDEO_ASPECT_16_9)) {
            gx_mark_changed(menu);
            return GX_SETTINGS_MENU_VALUE_CHANGED;
        }
        return GX_SETTINGS_MENU_NO_CHANGE;
    }

    if (strcmp(item.id, "graphics.smoothing") == 0) {
        if (gx_libretro_host_set_video_smoothing(menu->host,
                                                  item.value == 0)) {
            gx_mark_changed(menu);
            return GX_SETTINGS_MENU_VALUE_CHANGED;
        }
    }

    if (item.kind == GX_SETTINGS_ITEM_SLIDER &&
        strcmp(item.id, "controls.deadzone") == 0) {
        int value = item.value + direction * item.step;
        if (value < item.minimum) value = item.minimum;
        if (value > item.maximum) value = item.maximum;
        if (value != item.value &&
            gx_libretro_host_set_stick_deadzone(menu->host,
                                                 (unsigned)value)) {
            gx_mark_changed(menu);
            return GX_SETTINGS_MENU_VALUE_CHANGED;
        }
    }

    return GX_SETTINGS_MENU_NO_CHANGE;
}

static gx_settings_menu_result gx_activate_item(gx_settings_menu *menu,
                                                 size_t index)
{
    gx_settings_menu_item_view item;

    if (!gx_settings_menu_get_item(menu, index, &item) ||
        !gx_item_selectable(&item))
        return GX_SETTINGS_MENU_NO_CHANGE;

    if (item.kind == GX_SETTINGS_ITEM_SUBMENU) {
        if (menu->depth >= GX_SETTINGS_MENU_STACK_MAX)
            return GX_SETTINGS_MENU_NO_CHANGE;
        menu->pages[menu->depth] = item.submenu_page;
        menu->selections[menu->depth] = 0U;
        ++menu->depth;
        gx_select_first(menu);
        return GX_SETTINGS_MENU_PAGE_CHANGED;
    }

    if (item.kind == GX_SETTINGS_ITEM_TOGGLE ||
        item.kind == GX_SETTINGS_ITEM_CHOICE)
        return gx_adjust_item(menu, index, 1);

    if (item.kind == GX_SETTINGS_ITEM_ACTION) {
        if (strcmp(item.id, "system.video_defaults") == 0) {
            if (gx_libretro_host_set_video_aspect(
                    menu->host, GX_VIDEO_ASPECT_4_3) &&
                gx_libretro_host_set_video_smoothing(menu->host, false)) {
                gx_mark_changed(menu);
                return GX_SETTINGS_MENU_ACTION_COMPLETED;
            }
        } else if (strcmp(item.id, "system.core_defaults") == 0) {
            if (gx_libretro_host_reset_all_options(menu->host) ==
                GX_CORE_SETTINGS_OK) {
                gx_mark_changed(menu);
                return GX_SETTINGS_MENU_ACTION_COMPLETED;
            }
        }
    }

    return GX_SETTINGS_MENU_NO_CHANGE;
}

static gx_settings_menu_result gx_back(gx_settings_menu *menu)
{
    if (menu->depth == 0U)
        return GX_SETTINGS_MENU_NO_CHANGE;
    if (menu->depth == 1U) {
        menu->depth = 0U;
        return GX_SETTINGS_MENU_CLOSED;
    }

    --menu->depth;
    return GX_SETTINGS_MENU_PAGE_CHANGED;
}

gx_settings_menu_result gx_settings_menu_handle_input(
    gx_settings_menu *menu, gx_settings_menu_input input)
{
    size_t selected;

    if (menu == NULL)
        return GX_SETTINGS_MENU_INVALID_ARGUMENT;
    if (menu->depth == 0U)
        return GX_SETTINGS_MENU_NO_CHANGE;

    switch (input) {
    case GX_SETTINGS_INPUT_UP:
        return gx_move_selection(menu, -1)
            ? GX_SETTINGS_MENU_SELECTION_CHANGED
            : GX_SETTINGS_MENU_NO_CHANGE;
    case GX_SETTINGS_INPUT_DOWN:
        return gx_move_selection(menu, 1)
            ? GX_SETTINGS_MENU_SELECTION_CHANGED
            : GX_SETTINGS_MENU_NO_CHANGE;
    case GX_SETTINGS_INPUT_LEFT:
        selected = menu->selections[menu->depth - 1U];
        return gx_adjust_item(menu, selected, -1);
    case GX_SETTINGS_INPUT_RIGHT:
        selected = menu->selections[menu->depth - 1U];
        return gx_adjust_item(menu, selected, 1);
    case GX_SETTINGS_INPUT_CONFIRM:
        selected = menu->selections[menu->depth - 1U];
        return gx_activate_item(menu, selected);
    case GX_SETTINGS_INPUT_BACK:
        return gx_back(menu);
    default:
        return GX_SETTINGS_MENU_NO_CHANGE;
    }
}

bool gx_settings_menu_take_values_changed(gx_settings_menu *menu)
{
    bool changed;

    if (menu == NULL)
        return false;

    changed = menu->values_changed;
    menu->values_changed = false;
    return changed;
}
