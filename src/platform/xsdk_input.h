#ifndef GX_XSDK_INPUT_H
#define GX_XSDK_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include "controller_mapping.h"
#include "quick_menu_hotkey.h"
#include <xsdk/kernel.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct gx_xsdk_input {
    INPUT_STATE physical[2];
    gx_xbox_pad_sample sample[2];
    gx_libretro_pad_state port[2];
    gx_quick_menu_hotkey quick_menu;
    unsigned deadzone_percent;
    bool sampled;
} gx_xsdk_input;

/* Initialize once before entering the frontend frame loop. */
void gx_xsdk_input_init(gx_xsdk_input *input);

/* Apply a rescaled deadzone to both players' analog sticks; accepted range 0..50. */
bool gx_xsdk_input_set_deadzone(gx_xsdk_input *input,
                                unsigned deadzone_percent);
unsigned gx_xsdk_input_get_deadzone(const gx_xsdk_input *input);

/*
 * Polls XamInputGetState for user slots 0 and 1 exactly once each, maps them
 * independently to libretro ports 0 and 1, and updates the P1 L3+R3 hotkey.
 * Call once per frame before core input_state queries.
 */
gx_quick_menu_event gx_xsdk_input_poll(gx_xsdk_input *input);

/* Samples both pads for launcher UI without arming the in-game L3+R3 chord. */
void gx_xsdk_input_poll_frontend(gx_xsdk_input *input);

/* Cached state accessors; neither function performs another XInput poll. */
const gx_libretro_pad_state *gx_xsdk_input_port(const gx_xsdk_input *input,
                                                unsigned port);
bool gx_xsdk_input_menu_open(const gx_xsdk_input *input);
bool gx_xsdk_input_blocks_core(const gx_xsdk_input *input);

#ifdef __cplusplus
}
#endif

#endif /* GX_XSDK_INPUT_H */
