#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "xsdk_input.h"

typedef struct gx_test_input_response {
    uint32_t status;
    INPUT_STATE state;
    unsigned calls;
    uint32_t last_flags;
} gx_test_input_response;

static gx_test_input_response responses[2];

uint32_t XamInputGetState(uint32_t user_index, uint32_t flags,
                          INPUT_STATE *state)
{
    gx_test_input_response *response;

    if (user_index >= 2U || state == NULL)
        return ERROR_INVALID_PARAMETER;

    response = &responses[user_index];
    ++response->calls;
    response->last_flags = flags;

    if (response->status != ERROR_SUCCESS)
        return response->status;

    *state = response->state;
    return ERROR_SUCCESS;
}

static void reset_test_api(void)
{
    memset(responses, 0, sizeof(responses));
}

static void test_one_poll_per_slot_and_cached_access(void)
{
    gx_xsdk_input input;
    const gx_libretro_pad_state *p1;
    const gx_libretro_pad_state *p2;
    gx_quick_menu_event event;

    reset_test_api();
    responses[0].state.gamepad.buttons =
        INPUT_GAMEPAD_A | INPUT_GAMEPAD_DPAD_LEFT |
        INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB;
    responses[0].state.gamepad.thumb_lx = 1234;
    responses[0].state.gamepad.thumb_ly = -2345;
    responses[0].state.gamepad.left_trigger = 63U;

    responses[1].state.gamepad.buttons =
        INPUT_GAMEPAD_B | INPUT_GAMEPAD_DPAD_RIGHT;
    responses[1].state.gamepad.thumb_rx = -3456;
    responses[1].state.gamepad.thumb_ry = 4567;
    responses[1].state.gamepad.right_trigger = 64U;

    gx_xsdk_input_init(&input);
    event = gx_xsdk_input_poll(&input);

    assert(event == GX_QUICK_MENU_EVENT_OPENED);
    assert(gx_xsdk_input_menu_open(&input));
    assert(gx_xsdk_input_blocks_core(&input));
    assert(responses[0].calls == 1U);
    assert(responses[1].calls == 1U);
    assert(responses[0].last_flags == 0U);
    assert(responses[1].last_flags == 0U);

    p1 = gx_xsdk_input_port(&input, 0U);
    p2 = gx_xsdk_input_port(&input, 1U);
    assert(p1 != NULL && p1->connected);
    assert(p2 != NULL && p2->connected);
    assert(gx_controller_libretro_button(p1, GX_RETRO_JOYPAD_B));
    assert(gx_controller_libretro_button(p1, GX_RETRO_JOYPAD_LEFT));
    assert(!gx_controller_libretro_button(p1, GX_RETRO_JOYPAD_A));
    assert(gx_controller_libretro_button(p2, GX_RETRO_JOYPAD_A));
    assert(gx_controller_libretro_button(p2, GX_RETRO_JOYPAD_RIGHT));
    assert(!gx_controller_libretro_button(p2, GX_RETRO_JOYPAD_B));
    assert(p1->analog[0][0] == 1234);
    assert(p1->analog[0][1] == 2345);
    assert(p2->analog[1][0] == -3456);
    assert(p2->analog[1][1] == -4567);
    assert(!gx_controller_libretro_button(p1, GX_RETRO_JOYPAD_L2));
    assert(gx_controller_libretro_button(p2, GX_RETRO_JOYPAD_R2));

    /* Accessors read the frame snapshot; they never poll XAM a second time. */
    assert(gx_xsdk_input_port(&input, 0U) == p1);
    assert(gx_xsdk_input_port(&input, 1U) == p2);
    assert(gx_xsdk_input_port(&input, 2U) == NULL);
    assert(responses[0].calls == 1U);
    assert(responses[1].calls == 1U);

    /* A held chord must not toggle the overlay again on the next frame. */
    assert(gx_xsdk_input_poll(&input) == GX_QUICK_MENU_EVENT_NONE);
    assert(responses[0].calls == 2U);
    assert(responses[1].calls == 2U);
    assert(gx_xsdk_input_menu_open(&input));
}

static void test_hotkey_release_rearm_and_consume_until_release(void)
{
    gx_xsdk_input input;

    reset_test_api();
    responses[0].state.gamepad.buttons =
        INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB;
    gx_xsdk_input_init(&input);

    assert(gx_xsdk_input_poll(&input) == GX_QUICK_MENU_EVENT_OPENED);
    assert(gx_xsdk_input_blocks_core(&input));

    /* Partial release is not enough to re-arm the chord. */
    responses[0].state.gamepad.buttons = INPUT_GAMEPAD_RIGHT_THUMB;
    assert(gx_xsdk_input_poll(&input) == GX_QUICK_MENU_EVENT_NONE);
    responses[0].state.gamepad.buttons =
        INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB;
    assert(gx_xsdk_input_poll(&input) == GX_QUICK_MENU_EVENT_NONE);
    assert(gx_xsdk_input_menu_open(&input));

    /* Close immediately on the next chord after both buttons were released. */
    responses[0].state.gamepad.buttons = 0U;
    assert(gx_xsdk_input_poll(&input) == GX_QUICK_MENU_EVENT_NONE);
    assert(gx_xsdk_input_menu_open(&input));
    assert(gx_xsdk_input_blocks_core(&input));

    responses[0].state.gamepad.buttons =
        INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB;
    assert(gx_xsdk_input_poll(&input) == GX_QUICK_MENU_EVENT_CLOSED);
    assert(!gx_xsdk_input_menu_open(&input));
    assert(gx_xsdk_input_blocks_core(&input));

    /* Keep consuming input until the physical chord has been released. */
    assert(gx_xsdk_input_poll(&input) == GX_QUICK_MENU_EVENT_NONE);
    assert(gx_xsdk_input_blocks_core(&input));
    responses[0].state.gamepad.buttons = 0U;
    assert(gx_xsdk_input_poll(&input) == GX_QUICK_MENU_EVENT_NONE);
    assert(!gx_xsdk_input_blocks_core(&input));
}

static void test_deadzone_is_applied_to_both_analog_ports(void)
{
    gx_xsdk_input input;
    const gx_libretro_pad_state *p1;
    const gx_libretro_pad_state *p2;

    reset_test_api();
    responses[0].state.gamepad.thumb_lx = 16000;
    responses[1].state.gamepad.thumb_lx = 24000;
    gx_xsdk_input_init(&input);

    assert(gx_xsdk_input_get_deadzone(&input) == 0U);
    assert(gx_xsdk_input_set_deadzone(&input, 50U));
    assert(!gx_xsdk_input_set_deadzone(&input, 51U));
    assert(gx_xsdk_input_get_deadzone(&input) == 50U);

    assert(gx_xsdk_input_poll(&input) == GX_QUICK_MENU_EVENT_NONE);
    p1 = gx_xsdk_input_port(&input, 0U);
    p2 = gx_xsdk_input_port(&input, 1U);
    assert(p1 != NULL && p2 != NULL);
    assert(p1->analog[0][0] == 0);
    assert(p2->analog[0][0] > 0);
    assert(p2->analog[0][0] < 24000);
    assert(responses[0].calls == 1U);
    assert(responses[1].calls == 1U);

    assert(gx_xsdk_input_set_deadzone(&input, 0U));
    assert(gx_xsdk_input_get_deadzone(&input) == 0U);
}

static void test_disconnect_clears_only_the_disconnected_port(void)
{
    gx_xsdk_input input;
    const gx_libretro_pad_state *p1;
    const gx_libretro_pad_state *p2;

    reset_test_api();
    responses[0].state.gamepad.buttons = INPUT_GAMEPAD_A;
    responses[1].status = ERROR_INVALID_PARAMETER;
    gx_xsdk_input_init(&input);

    assert(gx_xsdk_input_poll(&input) == GX_QUICK_MENU_EVENT_NONE);
    p1 = gx_xsdk_input_port(&input, 0U);
    p2 = gx_xsdk_input_port(&input, 1U);
    assert(p1 != NULL && p1->connected);
    assert(gx_controller_libretro_button(p1, GX_RETRO_JOYPAD_B));
    assert(p2 != NULL && !p2->connected);
    assert(p2->joypad_mask == 0U);
    assert(p2->analog[0][0] == 0);
    assert(p2->analog[1][1] == 0);
}

int main(void)
{
    test_one_poll_per_slot_and_cached_access();
    test_hotkey_release_rearm_and_consume_until_release();
    test_deadzone_is_applied_to_both_analog_ports();
    test_disconnect_clears_only_the_disconnected_port();
    puts("PASS: XSDK dual-controller input adapter tests");
    return 0;
}
