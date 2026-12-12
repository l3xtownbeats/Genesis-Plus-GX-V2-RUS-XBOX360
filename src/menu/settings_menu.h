#ifndef GX_SETTINGS_MENU_H
#define GX_SETTINGS_MENU_H

#include <stdbool.h>
#include <stddef.h>

#include "libretro_host.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { GX_SETTINGS_MENU_STACK_MAX = 8U };

typedef enum gx_settings_page_id {
    GX_SETTINGS_PAGE_ROOT = 0,
    GX_SETTINGS_PAGE_DISPLAY,
    GX_SETTINGS_PAGE_GRAPHICS,
    GX_SETTINGS_PAGE_COLOUR,
    GX_SETTINGS_PAGE_AUDIO,
    GX_SETTINGS_PAGE_CONTROLS,
    GX_SETTINGS_PAGE_GAME_SAVES,
    GX_SETTINGS_PAGE_SYSTEM,
    GX_SETTINGS_PAGE_MENU_STYLE
} gx_settings_page_id;

/* Mirrors the menu item vocabulary used by the SMAS-Xbox-360 menu. */
typedef enum gx_settings_item_kind {
    GX_SETTINGS_ITEM_ACTION = 0,
    GX_SETTINGS_ITEM_CHOICE,
    GX_SETTINGS_ITEM_SLIDER,
    GX_SETTINGS_ITEM_TOGGLE,
    GX_SETTINGS_ITEM_SUBMENU,
    GX_SETTINGS_ITEM_BIND,
    GX_SETTINGS_ITEM_LABEL,
    GX_SETTINGS_ITEM_SEPARATOR
} gx_settings_item_kind;

typedef enum gx_settings_menu_input {
    GX_SETTINGS_INPUT_UP = 0,
    GX_SETTINGS_INPUT_DOWN,
    GX_SETTINGS_INPUT_LEFT,
    GX_SETTINGS_INPUT_RIGHT,
    GX_SETTINGS_INPUT_CONFIRM,
    GX_SETTINGS_INPUT_BACK
} gx_settings_menu_input;

typedef enum gx_settings_menu_result {
    GX_SETTINGS_MENU_NO_CHANGE = 0,
    GX_SETTINGS_MENU_SELECTION_CHANGED,
    GX_SETTINGS_MENU_VALUE_CHANGED,
    GX_SETTINGS_MENU_PAGE_CHANGED,
    GX_SETTINGS_MENU_CLOSED,
    GX_SETTINGS_MENU_ACTION_COMPLETED,
    GX_SETTINGS_MENU_CONFIRMATION_REQUIRED,
    GX_SETTINGS_MENU_ACTION_CANCELLED,
    GX_SETTINGS_MENU_INVALID_ARGUMENT = -1
} gx_settings_menu_result;

typedef struct gx_settings_menu_item_view {
    gx_settings_item_kind kind;
    const char *id;
    const char *label;
    const char *help;
    const char *value_text;
    const char *suffix;
    const char *const *choice_values;
    const char *const *choice_labels;
    size_t choice_count;
    int value;
    int minimum;
    int maximum;
    int step;
    gx_settings_page_id submenu_page;
    bool enabled;
    bool from_core;
    size_t core_option_index;
} gx_settings_menu_item_view;

typedef void (*gx_settings_menu_changed_fn)(void *context);

typedef enum gx_settings_confirmation_action {
    GX_SETTINGS_CONFIRM_NONE = 0,
    GX_SETTINGS_CONFIRM_VIDEO_DEFAULTS,
    GX_SETTINGS_CONFIRM_CORE_DEFAULTS
} gx_settings_confirmation_action;

typedef struct gx_settings_menu {
    gx_libretro_host *host;
    gx_settings_page_id pages[GX_SETTINGS_MENU_STACK_MAX];
    size_t selections[GX_SETTINGS_MENU_STACK_MAX];
    size_t depth;
    gx_settings_menu_changed_fn on_changed;
    void *changed_context;
    bool values_changed;
    gx_settings_confirmation_action pending_confirmation;
} gx_settings_menu;

/* The menu owns only navigation state; host/core settings remain host-owned. */
void gx_settings_menu_init(gx_settings_menu *menu,
                           gx_libretro_host *host,
                           gx_settings_menu_changed_fn on_changed,
                           void *changed_context);
bool gx_settings_menu_show(gx_settings_menu *menu);
bool gx_settings_menu_is_open(const gx_settings_menu *menu);
gx_settings_page_id gx_settings_menu_current_page(const gx_settings_menu *menu);
const char *gx_settings_menu_page_title(gx_settings_page_id page);
size_t gx_settings_menu_depth(const gx_settings_menu *menu);
size_t gx_settings_menu_selected_index(const gx_settings_menu *menu);
size_t gx_settings_menu_item_count(const gx_settings_menu *menu);
bool gx_settings_menu_get_item(const gx_settings_menu *menu,
                               size_t index,
                               gx_settings_menu_item_view *item);
gx_settings_menu_result gx_settings_menu_handle_input(
    gx_settings_menu *menu, gx_settings_menu_input input);
bool gx_settings_menu_take_values_changed(gx_settings_menu *menu);
bool gx_settings_menu_confirmation_pending(const gx_settings_menu *menu);
const char *gx_settings_menu_confirmation_title(const gx_settings_menu *menu);
const char *gx_settings_menu_confirmation_message(const gx_settings_menu *menu);

#ifdef __cplusplus
}
#endif

#endif /* GX_SETTINGS_MENU_H */
