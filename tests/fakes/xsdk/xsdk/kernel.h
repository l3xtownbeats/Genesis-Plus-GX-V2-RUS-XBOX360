#ifndef GX_TEST_XSDK_KERNEL_H
#define GX_TEST_XSDK_KERNEL_H

/*
 * Host-test shim for the small XSDK kernel input surface used by xsdk_input.c.
 * These declarations mirror xenosworks/xsdk/include/xsdk/kernel.h; production
 * builds must include the real XSDK header instead of this test-only shim.
 */
#include <stdint.h>

enum {
    INPUT_GAMEPAD_DPAD_UP = 0x0001,
    INPUT_GAMEPAD_DPAD_DOWN = 0x0002,
    INPUT_GAMEPAD_DPAD_LEFT = 0x0004,
    INPUT_GAMEPAD_DPAD_RIGHT = 0x0008,
    INPUT_GAMEPAD_START = 0x0010,
    INPUT_GAMEPAD_BACK = 0x0020,
    INPUT_GAMEPAD_LEFT_THUMB = 0x0040,
    INPUT_GAMEPAD_RIGHT_THUMB = 0x0080,
    INPUT_GAMEPAD_LEFT_SHOULDER = 0x0100,
    INPUT_GAMEPAD_RIGHT_SHOULDER = 0x0200,
    INPUT_GAMEPAD_GUIDE = 0x0400,
    INPUT_GAMEPAD_A = 0x1000,
    INPUT_GAMEPAD_B = 0x2000,
    INPUT_GAMEPAD_X = 0x4000,
    INPUT_GAMEPAD_Y = 0x8000
};

typedef struct {
    uint16_t buttons;
    uint8_t left_trigger;
    uint8_t right_trigger;
    int16_t thumb_lx;
    int16_t thumb_ly;
    int16_t thumb_rx;
    int16_t thumb_ry;
} INPUT_GAMEPAD;

typedef struct {
    uint32_t packet_number;
    INPUT_GAMEPAD gamepad;
} INPUT_STATE;

enum {
    ERROR_SUCCESS = 0,
    ERROR_INVALID_PARAMETER = 0x57
};

uint32_t XamInputGetState(uint32_t user_index, uint32_t flags,
                          INPUT_STATE *state);

#endif /* GX_TEST_XSDK_KERNEL_H */
