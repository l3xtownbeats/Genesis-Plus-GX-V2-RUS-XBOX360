#ifndef GX_QUICK_MENU_HOTKEY_H
#define GX_QUICK_MENU_HOTKEY_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum gx_quick_menu_event {
    GX_QUICK_MENU_EVENT_NONE = 0,
    GX_QUICK_MENU_EVENT_OPENED,
    GX_QUICK_MENU_EVENT_CLOSED
} gx_quick_menu_event;

typedef struct gx_quick_menu_hotkey {
    bool previous_chord_down;
    bool menu_open;
    bool wait_for_chord_release;
} gx_quick_menu_hotkey;

/* Initialize once when the frontend/host starts. */
void gx_quick_menu_hotkey_init(gx_quick_menu_hotkey *state);

/*
 * Feed the sampled L3/R3 state from Player 1 (XInput slot 0) once per input
 * poll. The menu toggles on the first sample where both are down; there is
 * deliberately no hold timer or wall-clock delay.
 *
 * A press is latched until BOTH buttons are released. This prevents a held
 * chord, or a partial release/re-press, from toggling the menu repeatedly.
 */
gx_quick_menu_event gx_quick_menu_hotkey_update(
    gx_quick_menu_hotkey *state,
    bool player1_l3_down,
    bool player1_r3_down);

/* True while the overlay is open. */
/* Close from an on-screen Resume action; still wait for L3/R3 release. */
void gx_quick_menu_hotkey_close(gx_quick_menu_hotkey *state);
bool gx_quick_menu_is_open(const gx_quick_menu_hotkey *state);

/*
 * The host must not advance retro_run() while this is true. That pauses the
 * emulated game under the overlay and also gates the first frame after closing
 * until the user releases the L3+R3 chord.
 */
bool gx_quick_menu_blocks_core(const gx_quick_menu_hotkey *state);

#ifdef __cplusplus
}
#endif

#endif /* GX_QUICK_MENU_HOTKEY_H */
