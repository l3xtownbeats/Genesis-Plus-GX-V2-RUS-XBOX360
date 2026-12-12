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

static int16_t gx_deadzone_axis(int16_t input, int32_t threshold)
{
    int32_t value = input;
    int32_t magnitude = value < 0 ? -value : value;
    int32_t scaled;
    const int32_t range = 32767 - threshold;

    if (magnitude <= threshold || range <= 0)
        return 0;

    if (magnitude > 32767)
        magnitude = 32767;

    scaled = ((magnitude - threshold) * 32767 + range / 2) / range;
    if (scaled > 32767)
        scaled = 32767;

    return (int16_t)(value < 0 ? -scaled : scaled);
}

void gx_controller_apply_deadzone(gx_libretro_pad_state *state,
                                  unsigned deadzone_percent)
{
    int32_t threshold;
    unsigned stick;
    unsigned axis;

    if (state == NULL || !state->connected || deadzone_percent == 0U)
        return;

    if (deadzone_percent > 50U)
        deadzone_percent = 50U;

    threshold = (32767 * (int32_t)deadzone_percent) / 100;
    for (stick = 0U; stick < 2U; ++stick) {
        for (axis = 0U; axis < 2U; ++axis)
            state->analog[stick][axis] =
                gx_deadzone_axis(state->analog[stick][axis], threshold);
    }
}

bool gx_controller_libretro_button(const gx_libretro_pad_state *state,
                                   unsigned libretro_button_id)
{
    if (state == NULL || !state->connected || libretro_button_id >= 16U)
        return false;
    return (state->joypad_mask & (uint16_t)(1U << libretro_button_id)) != 0U;
}
