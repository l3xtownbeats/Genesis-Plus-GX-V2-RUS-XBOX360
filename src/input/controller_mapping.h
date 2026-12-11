#ifndef GX_CONTROLLER_MAPPING_H
#define GX_CONTROLLER_MAPPING_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Snapshot taken exactly once from one XInput/XSDK controller slot.
 * Buttons are semantic fields so the mapping can be host-tested without the
 * Xbox SDK headers or hardware.
 */
typedef struct gx_xbox_pad_sample {
    bool connected;
    bool dpad_up;
    bool dpad_down;
    bool dpad_left;
    bool dpad_right;
    bool button_a;
    bool button_b;
    bool button_x;
    bool button_y;
    bool start;
    bool back;
    bool left_shoulder;
    bool right_shoulder;
    bool left_thumb;
    bool right_thumb;
    uint8_t left_trigger;
    uint8_t right_trigger;
    int16_t thumb_lx;
    int16_t thumb_ly;
    int16_t thumb_rx;
    int16_t thumb_ry;
} gx_xbox_pad_sample;

typedef struct gx_libretro_pad_state {
    uint16_t joypad_mask;
    int16_t analog[2][2]; /* [0]=left stick, [1]=right stick; Y positive down */
    bool connected;
} gx_libretro_pad_state;

/* Libretro RETRO_DEVICE_ID_JOYPAD_* bit positions from libretro.h. */
enum {
    GX_RETRO_JOYPAD_B = 0,
    GX_RETRO_JOYPAD_Y = 1,
    GX_RETRO_JOYPAD_SELECT = 2,
    GX_RETRO_JOYPAD_START = 3,
    GX_RETRO_JOYPAD_UP = 4,
    GX_RETRO_JOYPAD_DOWN = 5,
    GX_RETRO_JOYPAD_LEFT = 6,
    GX_RETRO_JOYPAD_RIGHT = 7,
    GX_RETRO_JOYPAD_A = 8,
    GX_RETRO_JOYPAD_X = 9,
    GX_RETRO_JOYPAD_L = 10,
    GX_RETRO_JOYPAD_R = 11,
    GX_RETRO_JOYPAD_L2 = 12,
    GX_RETRO_JOYPAD_R2 = 13
};

/*
 * Map one physical controller snapshot to one independent libretro port.
 * The left/right thumb clicks are intentionally consumed by the launcher
 * hotkey path and are not passed into Genesis gameplay.
 */
void gx_controller_map_to_libretro(const gx_xbox_pad_sample *sample,
                                   gx_libretro_pad_state *output);

/* Apply a rescaled radial-per-axis deadzone to both sticks (0..50 percent). */
void gx_controller_apply_deadzone(gx_libretro_pad_state *state,
                                  unsigned deadzone_percent);

/* Read a named libretro joypad button from a cached mapped snapshot. */
bool gx_controller_libretro_button(const gx_libretro_pad_state *state,
                                   unsigned libretro_button_id);

#ifdef __cplusplus
}
#endif

#endif /* GX_CONTROLLER_MAPPING_H */
