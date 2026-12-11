#include <assert.h>
#include <stdio.h>

#include "quick_menu_hotkey.h"

static void test_immediate_open_and_hold_latch(void)
{
    gx_quick_menu_hotkey state;
    gx_quick_menu_hotkey_init(&state);

    assert(!gx_quick_menu_is_open(&state));
    assert(!gx_quick_menu_blocks_core(&state));

    /* First sample containing the full chord opens immediately. */
    assert(gx_quick_menu_hotkey_update(&state, true, true) ==
           GX_QUICK_MENU_EVENT_OPENED);
    assert(gx_quick_menu_is_open(&state));
    assert(gx_quick_menu_blocks_core(&state));

    /* An arbitrarily long hold must not retrigger. */
    for (unsigned i = 0; i < 100000U; ++i) {
        assert(gx_quick_menu_hotkey_update(&state, true, true) ==
               GX_QUICK_MENU_EVENT_NONE);
    }
    assert(gx_quick_menu_is_open(&state));
}

static void test_release_rearm_and_immediate_close(void)
{
    gx_quick_menu_hotkey state;
    gx_quick_menu_hotkey_init(&state);

    assert(gx_quick_menu_hotkey_update(&state, true, true) ==
           GX_QUICK_MENU_EVENT_OPENED);
    assert(gx_quick_menu_hotkey_update(&state, false, true) ==
           GX_QUICK_MENU_EVENT_NONE);
    assert(gx_quick_menu_is_open(&state));
    assert(gx_quick_menu_blocks_core(&state));

    /* Partial release/re-press is not a second chord. */
    assert(gx_quick_menu_hotkey_update(&state, true, true) ==
           GX_QUICK_MENU_EVENT_NONE);
    assert(gx_quick_menu_is_open(&state));

    /* Both released: re-arm, but keep the open overlay paused. */
    assert(gx_quick_menu_hotkey_update(&state, false, false) ==
           GX_QUICK_MENU_EVENT_NONE);
    assert(gx_quick_menu_is_open(&state));
    assert(gx_quick_menu_blocks_core(&state));

    /* Next full chord closes immediately. */
    assert(gx_quick_menu_hotkey_update(&state, true, true) ==
           GX_QUICK_MENU_EVENT_CLOSED);
    assert(!gx_quick_menu_is_open(&state));
    assert(gx_quick_menu_blocks_core(&state));

    /* Closing never leaks the held chord into the first resumed game frame. */
    assert(gx_quick_menu_hotkey_update(&state, true, true) ==
           GX_QUICK_MENU_EVENT_NONE);
    assert(gx_quick_menu_blocks_core(&state));
    assert(gx_quick_menu_hotkey_update(&state, false, true) ==
           GX_QUICK_MENU_EVENT_NONE);
    assert(gx_quick_menu_blocks_core(&state));
    assert(gx_quick_menu_hotkey_update(&state, false, false) ==
           GX_QUICK_MENU_EVENT_NONE);
    assert(!gx_quick_menu_blocks_core(&state));
}

static void test_single_stick_does_not_open_menu(void)
{
    gx_quick_menu_hotkey state;
    gx_quick_menu_hotkey_init(&state);

    assert(gx_quick_menu_hotkey_update(&state, true, false) ==
           GX_QUICK_MENU_EVENT_NONE);
    assert(gx_quick_menu_hotkey_update(&state, false, true) ==
           GX_QUICK_MENU_EVENT_NONE);
    assert(gx_quick_menu_hotkey_update(&state, false, false) ==
           GX_QUICK_MENU_EVENT_NONE);
    assert(!gx_quick_menu_is_open(&state));
    assert(!gx_quick_menu_blocks_core(&state));
}

static void test_repeated_open_close_cycles(void)
{
    gx_quick_menu_hotkey state;
    gx_quick_menu_hotkey_init(&state);

    for (unsigned i = 0; i < 1000U; ++i) {
        assert(gx_quick_menu_hotkey_update(&state, true, true) ==
               GX_QUICK_MENU_EVENT_OPENED);
        assert(gx_quick_menu_blocks_core(&state));
        assert(gx_quick_menu_hotkey_update(&state, false, false) ==
               GX_QUICK_MENU_EVENT_NONE);
        assert(gx_quick_menu_is_open(&state));
        assert(gx_quick_menu_hotkey_update(&state, true, true) ==
               GX_QUICK_MENU_EVENT_CLOSED);
        assert(gx_quick_menu_blocks_core(&state));
        assert(gx_quick_menu_hotkey_update(&state, false, false) ==
               GX_QUICK_MENU_EVENT_NONE);
        assert(!gx_quick_menu_is_open(&state));
        assert(!gx_quick_menu_blocks_core(&state));
    }
}

int main(void)
{
    test_immediate_open_and_hold_latch();
    test_release_rearm_and_immediate_close();
    test_single_stick_does_not_open_menu();
    test_repeated_open_close_cycles();
    puts("PASS: quick-menu L3+R3 hotkey state-machine tests");
    return 0;
}
