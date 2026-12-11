#include <assert.h>
#include <stdio.h>

#include "rom_extension_filter.h"

static const char core_extensions[] =
    "m3u|mdx|md|smd|gen|bin|cue|iso|chd|bms|sms|gg|sg|68k|sgd";

static void test_core_reported_formats(void)
{
    assert(gx_rom_extension_is_supported("Sonic.bin", core_extensions));
    assert(gx_rom_extension_is_supported("Roms/GoldenAxe.MD", core_extensions));
    assert(gx_rom_extension_is_supported("game:\\Roms\\M3U_LIST.M3U", core_extensions));
    assert(gx_rom_extension_is_supported("cd/Disc.cue", core_extensions));
    assert(gx_rom_extension_is_supported("disc.CHd", core_extensions));
    assert(gx_rom_extension_is_supported("title.68K", core_extensions));
    assert(gx_rom_extension_is_supported("title.SGD", core_extensions));
}

static void test_rejections(void)
{
    assert(!gx_rom_extension_is_supported("game.zip", core_extensions));
    assert(!gx_rom_extension_is_supported("game.bin.bak", core_extensions));
    assert(!gx_rom_extension_is_supported("game", core_extensions));
    assert(!gx_rom_extension_is_supported(".bin", core_extensions));
    assert(!gx_rom_extension_is_supported("folder.name/", core_extensions));
    assert(!gx_rom_extension_is_supported("game.", core_extensions));
    assert(!gx_rom_extension_is_supported("folder.bin/game", core_extensions));
    assert(!gx_rom_extension_is_supported("game.bin", "zip|7z|rar"));
}

static void test_whitespace_and_invalid_arguments(void)
{
    assert(gx_rom_extension_is_supported("game.GEN", " bin | GEN | md "));
    assert(!gx_rom_extension_is_supported("game.gen", " || "));
    assert(!gx_rom_extension_is_supported(NULL, core_extensions));
    assert(!gx_rom_extension_is_supported("game.bin", NULL));
    assert(!gx_rom_extension_is_supported("", core_extensions));
    assert(!gx_rom_extension_is_supported("game.bin", ""));
}

int main(void)
{
    test_core_reported_formats();
    test_rejections();
    test_whitespace_and_invalid_arguments();
    puts("PASS: ROM extension filter tests");
    return 0;
}
