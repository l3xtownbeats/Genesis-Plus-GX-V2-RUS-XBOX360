#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "launcher_state_store.h"

static void fill(gx_rom_entry *entry, const char *path)
{
    const int n = snprintf(entry->path, sizeof(entry->path), "%s", path);
    assert(n > 0 && (size_t)n < sizeof(entry->path));
}

int main(void)
{
    gx_rom_entry source[3] = {{{0}}};
    gx_rom_entry current[4] = {{{0}}};
    bool source_fav[3] = { true, false, true };
    uint64_t source_played[3] = { 12U, 0U, 77U };
    bool current_fav[4] = { false, false, false, false };
    uint64_t current_played[4] = { 0U, 0U, 0U, 0U };
    char buffer[GX_LAUNCHER_STATE_BUFFER_BYTES];
    size_t written = 0U;

    fill(&source[0], "game:/Roms/Sonic.bin");
    fill(&source[1], "game:/Roms/Altered Beast.bin");
    fill(&source[2], "game:/Roms/Golden Axe.bin");
    fill(&current[0], "game:/Roms/Golden Axe.bin");
    fill(&current[1], "game:/Roms/New Game.bin");
    fill(&current[2], "game:/Roms/Sonic.bin");
    fill(&current[3], "game:/Roms/Altered Beast.bin");

    assert(gx_launcher_state_encode(source, source_fav, source_played, 3U,
                                    buffer, sizeof(buffer), &written));
    assert(written > 0U);
    assert(gx_launcher_state_decode(buffer, written, current, current_fav,
                                    current_played, 4U));
    assert(current_fav[0] && current_played[0] == 77U);
    assert(!current_fav[1] && current_played[1] == 0U);
    assert(current_fav[2] && current_played[2] == 12U);
    assert(!current_fav[3] && current_played[3] == 0U);

    buffer[written - 3U] ^= 1;
    assert(!gx_launcher_state_decode(buffer, written, current, current_fav,
                                     current_played, 4U));
    puts("PASS: launcher state persistence codec tests");
    return 0;
}
