#ifndef GX_XSDK_QUICK_MENU_ADAPTER_H
#define GX_XSDK_QUICK_MENU_ADAPTER_H

#include "quick_menu_hotkey.h"
#include <xsdk/kernel.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Translate one already-polled xSDK controller state into the hotkey state
 * machine. This helper NEVER calls XamInputGetState: the host must sample
 * player 1 once in its normal input path and pass that same snapshot here.
 */
static inline gx_quick_menu_event gx_quick_menu_hotkey_update_xsdk(
    gx_quick_menu_hotkey *hotkey,
    const INPUT_STATE *player1_state)
{
    const uint16_t buttons = player1_state != NULL
        ? player1_state->gamepad.buttons
        : 0U;

    return gx_quick_menu_hotkey_update(
        hotkey,
        (buttons & INPUT_GAMEPAD_LEFT_THUMB) != 0U,
        (buttons & INPUT_GAMEPAD_RIGHT_THUMB) != 0U);
}

#ifdef __cplusplus
}
#endif

#endif /* GX_XSDK_QUICK_MENU_ADAPTER_H */
