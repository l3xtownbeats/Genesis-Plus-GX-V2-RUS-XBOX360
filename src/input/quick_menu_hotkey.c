#include "quick_menu_hotkey.h"

#include <stddef.h>

void gx_quick_menu_hotkey_init(gx_quick_menu_hotkey *state)
{
    if (state == NULL)
        return;

    state->previous_chord_down = false;
    state->menu_open = false;
    state->wait_for_chord_release = false;
}

gx_quick_menu_event gx_quick_menu_hotkey_update(
    gx_quick_menu_hotkey *state,
    bool player1_l3_down,
    bool player1_r3_down)
{
    bool chord_down;
    gx_quick_menu_event event = GX_QUICK_MENU_EVENT_NONE;

    if (state == NULL)
        return GX_QUICK_MENU_EVENT_NONE;

    chord_down = player1_l3_down && player1_r3_down;

    /* Re-arm only after BOTH physical buttons have been released. */
    if (!player1_l3_down && !player1_r3_down)
        state->wait_for_chord_release = false;

    /* One immediate toggle on the rising edge; no timer, debounce or queue. */
    if (chord_down && !state->previous_chord_down &&
        !state->wait_for_chord_release) {
        state->menu_open = !state->menu_open;
        state->wait_for_chord_release = true;
        event = state->menu_open ? GX_QUICK_MENU_EVENT_OPENED
                                 : GX_QUICK_MENU_EVENT_CLOSED;
    }

    state->previous_chord_down = chord_down;
    return event;
}

void gx_quick_menu_hotkey_close(gx_quick_menu_hotkey *state)
{
    if (state == NULL || !state->menu_open)
        return;

    state->menu_open = false;
    state->wait_for_chord_release = true;
}

bool gx_quick_menu_is_open(const gx_quick_menu_hotkey *state)
{
    return state != NULL && state->menu_open;
}

bool gx_quick_menu_blocks_core(const gx_quick_menu_hotkey *state)
{
    return state != NULL &&
           (state->menu_open || state->wait_for_chord_release);
}
