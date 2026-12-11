#include "xsdk_input.h"

#include <stddef.h>
#include <string.h>

static void gx_copy_physical_state(const INPUT_STATE *state,
                                   bool connected,
                                   gx_xbox_pad_sample *sample)
{
    const INPUT_GAMEPAD *pad;

    memset(sample, 0, sizeof(*sample));
    if (!connected || state == NULL)
        return;

    pad = &state->gamepad;
    sample->connected = true;
    sample->dpad_up = (pad->buttons & INPUT_GAMEPAD_DPAD_UP) != 0U;
    sample->dpad_down = (pad->buttons & INPUT_GAMEPAD_DPAD_DOWN) != 0U;
    sample->dpad_left = (pad->buttons & INPUT_GAMEPAD_DPAD_LEFT) != 0U;
    sample->dpad_right = (pad->buttons & INPUT_GAMEPAD_DPAD_RIGHT) != 0U;
    sample->start = (pad->buttons & INPUT_GAMEPAD_START) != 0U;
    sample->back = (pad->buttons & INPUT_GAMEPAD_BACK) != 0U;
    sample->left_thumb = (pad->buttons & INPUT_GAMEPAD_LEFT_THUMB) != 0U;
    sample->right_thumb = (pad->buttons & INPUT_GAMEPAD_RIGHT_THUMB) != 0U;
    sample->left_shoulder = (pad->buttons & INPUT_GAMEPAD_LEFT_SHOULDER) != 0U;
    sample->right_shoulder = (pad->buttons & INPUT_GAMEPAD_RIGHT_SHOULDER) != 0U;
    sample->button_a = (pad->buttons & INPUT_GAMEPAD_A) != 0U;
    sample->button_b = (pad->buttons & INPUT_GAMEPAD_B) != 0U;
    sample->button_x = (pad->buttons & INPUT_GAMEPAD_X) != 0U;
    sample->button_y = (pad->buttons & INPUT_GAMEPAD_Y) != 0U;
    sample->left_trigger = pad->left_trigger;
    sample->right_trigger = pad->right_trigger;
    sample->thumb_lx = pad->thumb_lx;
    sample->thumb_ly = pad->thumb_ly;
    sample->thumb_rx = pad->thumb_rx;
    sample->thumb_ry = pad->thumb_ry;
}

void gx_xsdk_input_init(gx_xsdk_input *input)
{
    if (input == NULL)
        return;

    memset(input, 0, sizeof(*input));
    gx_quick_menu_hotkey_init(&input->quick_menu);
}

bool gx_xsdk_input_set_deadzone(gx_xsdk_input *input,
                                unsigned deadzone_percent)
{
    if (input == NULL || deadzone_percent > 50U)
        return false;

    input->deadzone_percent = deadzone_percent;
    return true;
}

unsigned gx_xsdk_input_get_deadzone(const gx_xsdk_input *input)
{
    return input != NULL ? input->deadzone_percent : 0U;
}

static gx_quick_menu_event gx_xsdk_input_poll_internal(
    gx_xsdk_input *input, bool enable_quick_menu)
{
    gx_quick_menu_event event = GX_QUICK_MENU_EVENT_NONE;
    unsigned slot;

    if (input == NULL)
        return GX_QUICK_MENU_EVENT_NONE;

    for (slot = 0U; slot < 2U; ++slot) {
        const uint32_t status = XamInputGetState(slot, 0U, &input->physical[slot]);
        const bool connected = status == ERROR_SUCCESS;

        if (!connected)
            memset(&input->physical[slot], 0, sizeof(input->physical[slot]));

        gx_copy_physical_state(&input->physical[slot], connected, &input->sample[slot]);
        gx_controller_map_to_libretro(&input->sample[slot], &input->port[slot]);
    }

    /* Use the very same P1 sample; do not make a second XamInputGetState call. */
    gx_controller_apply_deadzone(&input->port[0], input->deadzone_percent);
    gx_controller_apply_deadzone(&input->port[1], input->deadzone_percent);

    if (enable_quick_menu) {
        event = gx_quick_menu_hotkey_update(
            &input->quick_menu,
            input->sample[0].left_thumb,
            input->sample[0].right_thumb);
    }

    input->sampled = true;
    return event;
}

const gx_libretro_pad_state *gx_xsdk_input_port(const gx_xsdk_input *input,
                                                unsigned port)
{
    if (input == NULL || !input->sampled || port >= 2U)
        return NULL;
    return &input->port[port];
}

bool gx_xsdk_input_menu_open(const gx_xsdk_input *input)
{
    return input != NULL && gx_quick_menu_is_open(&input->quick_menu);
}

bool gx_xsdk_input_blocks_core(const gx_xsdk_input *input)
{
    return input != NULL && gx_quick_menu_blocks_core(&input->quick_menu);
}

gx_quick_menu_event gx_xsdk_input_poll(gx_xsdk_input *input)
{
    return gx_xsdk_input_poll_internal(input, true);
}

void gx_xsdk_input_poll_frontend(gx_xsdk_input *input)
{
    (void)gx_xsdk_input_poll_internal(input, false);
}
