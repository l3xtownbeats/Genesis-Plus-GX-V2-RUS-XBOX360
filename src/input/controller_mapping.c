#include "controller_mapping.h"

#include <stddef.h>
#include <string.h>

static void gx_set_button(uint16_t *mask, unsigned button_id, bool down)
{
    if (down && button_id < 16U)
        *mask = (uint16_t)(*mask | (uint16_t)(1U << button_id));
}

static int16_t gx_invert_axis(int16_t value)
{
    const int32_t inverted = -(int32_t)value;
    if (inverted > INT16_MAX)
        return INT16_MAX;
    if (inverted < INT16_MIN)
        return INT16_MIN;
    return (int16_t)inverted;
}

void gx_controller_map_to_libretro(const gx_xbox_pad_sample *sample,
                                   gx_libretro_pad_state *output)
{
    if (output == NULL)
        return;

    memset(output, 0, sizeof(*output));
    if (sample == NULL || !sample->connected)
        return;

    output->connected = true;

    /* Xbox face-button labels are mapped to Genesis/libretro button roles. */
    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_B, sample->button_a);
    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_A, sample->button_b);
    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_X, sample->button_y);
    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_Y, sample->button_x);

    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_UP, sample->dpad_up);
    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_DOWN, sample->dpad_down);
    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_LEFT, sample->dpad_left);
    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_RIGHT, sample->dpad_right);

    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_START, sample->start);
    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_SELECT, sample->back);
    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_L, sample->left_shoulder);
    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_R, sample->right_shoulder);

    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_L2, sample->left_trigger >= 64U);
    gx_set_button(&output->joypad_mask, GX_RETRO_JOYPAD_R2, sample->right_trigger >= 64U);

    /* L3/R3 are reserved for the immediate quick-menu chord, not Genesis input. */
    output->analog[0][0] = sample->thumb_lx;
    output->analog[0][1] = gx_invert_axis(sample->thumb_ly);
    output->analog[1][0] = sample->thumb_rx;
    output->analog[1][1] = gx_invert_axis(sample->thumb_ry);
}

bool gx_controller_libretro_button(const gx_libretro_pad_state *state,
                                   unsigned libretro_button_id)
{
    if (state == NULL || !state->connected || libretro_button_id >= 16U)
        return false;
    return (state->joypad_mask & (uint16_t)(1U << libretro_button_id)) != 0U;
}
