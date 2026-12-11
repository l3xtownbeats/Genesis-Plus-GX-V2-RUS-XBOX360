#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "controller_mapping.h"

static void test_p1_and_p2_are_independent(void)
{
    gx_xbox_pad_sample p1;
    gx_xbox_pad_sample p2;
    gx_libretro_pad_state port1;
    gx_libretro_pad_state port2;

    memset(&p1, 0, sizeof(p1));
    memset(&p2, 0, sizeof(p2));
    p1.connected = true;
    p2.connected = true;
    p1.button_a = true;
    p1.dpad_left = true;
    p1.thumb_lx = 1234;
    p2.button_b = true;
    p2.dpad_right = true;
    p2.thumb_ry = 5678;

    gx_controller_map_to_libretro(&p1, &port1);
    gx_controller_map_to_libretro(&p2, &port2);

    assert(port1.connected && port2.connected);
    assert(gx_controller_libretro_button(&port1, GX_RETRO_JOYPAD_B));
    assert(!gx_controller_libretro_button(&port1, GX_RETRO_JOYPAD_A));
    assert(gx_controller_libretro_button(&port1, GX_RETRO_JOYPAD_LEFT));
    assert(!gx_controller_libretro_button(&port1, GX_RETRO_JOYPAD_RIGHT));
    assert(gx_controller_libretro_button(&port2, GX_RETRO_JOYPAD_A));
    assert(!gx_controller_libretro_button(&port2, GX_RETRO_JOYPAD_B));
    assert(gx_controller_libretro_button(&port2, GX_RETRO_JOYPAD_RIGHT));
    assert(!gx_controller_libretro_button(&port2, GX_RETRO_JOYPAD_LEFT));
    assert(port1.analog[0][0] == 1234);
    assert(port2.analog[1][1] == -5678);
}

static void test_mode_start_and_hotkey_buttons(void)
{
    gx_xbox_pad_sample pad;
    gx_libretro_pad_state state;

    memset(&pad, 0, sizeof(pad));
    pad.connected = true;
    pad.back = true;
    pad.start = true;
    pad.left_thumb = true;
    pad.right_thumb = true;

    gx_controller_map_to_libretro(&pad, &state);

    assert(gx_controller_libretro_button(&state, GX_RETRO_JOYPAD_SELECT));
    assert(gx_controller_libretro_button(&state, GX_RETRO_JOYPAD_START));
    assert(!gx_controller_libretro_button(&state, 14U));
    assert(!gx_controller_libretro_button(&state, 15U));
}

static void test_disconnect_clears_state(void)
{
    gx_xbox_pad_sample pad;
    gx_libretro_pad_state state;

    memset(&pad, 0xFF, sizeof(pad));
    pad.connected = false;
    gx_controller_map_to_libretro(&pad, &state);

    assert(!state.connected);
    assert(state.joypad_mask == 0U);
    assert(!gx_controller_libretro_button(&state, GX_RETRO_JOYPAD_B));
    assert(state.analog[0][0] == 0);
    assert(state.analog[1][1] == 0);
}

static void test_analogue_y_saturation(void)
{
    gx_xbox_pad_sample pad;
    gx_libretro_pad_state state;

    memset(&pad, 0, sizeof(pad));
    pad.connected = true;
    pad.thumb_ly = INT16_MIN;
    pad.thumb_ry = INT16_MAX;

    gx_controller_map_to_libretro(&pad, &state);
    assert(state.analog[0][1] == INT16_MAX);
    assert(state.analog[1][1] == -INT16_MAX);
}

static void test_triggers_and_shoulders(void)
{
    gx_xbox_pad_sample pad;
    gx_libretro_pad_state state;

    memset(&pad, 0, sizeof(pad));
    pad.connected = true;
    pad.left_shoulder = true;
    pad.right_shoulder = true;
    pad.left_trigger = 63U;
    pad.right_trigger = 64U;

    gx_controller_map_to_libretro(&pad, &state);
    assert(gx_controller_libretro_button(&state, GX_RETRO_JOYPAD_L));
    assert(gx_controller_libretro_button(&state, GX_RETRO_JOYPAD_R));
    assert(!gx_controller_libretro_button(&state, GX_RETRO_JOYPAD_L2));
    assert(gx_controller_libretro_button(&state, GX_RETRO_JOYPAD_R2));
}

int main(void)
{
    test_p1_and_p2_are_independent();
    test_mode_start_and_hotkey_buttons();
    test_disconnect_clears_state();
    test_analogue_y_saturation();
    test_triggers_and_shoulders();
    puts("PASS: dual-controller mapping tests");
    return 0;
}
