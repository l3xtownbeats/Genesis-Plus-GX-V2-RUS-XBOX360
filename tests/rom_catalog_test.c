#define _POSIX_C_SOURCE 200809L

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "rom_catalog.h"

static const char core_extensions[] =
    "m3u|mdx|md|smd|gen|bin|cue|iso|chd|bms|sms|gg|sg|68k|sgd";

static void make_file(const char *path, const char *content)
{
    FILE *file = fopen(path, "wb");
    assert(file != NULL);
    assert(fwrite(content, 1U, strlen(content), file) == strlen(content));
    assert(fclose(file) == 0);
}

static void join_path(char *out, size_t out_bytes,
                      const char *parent, const char *name)
{
    const int written = snprintf(out, out_bytes, "%s/%s", parent, name);
    assert(written > 0);
    assert((size_t)written < out_bytes);
}

static void test_recursive_catalog_and_sorting(void)
{
    char root_template[] = "/tmp/gx-rom-catalog-XXXXXX";
    char *root = mkdtemp(root_template);
    char path[GX_ROM_PATH_MAX];
    char nested[GX_ROM_PATH_MAX];
    char deep[GX_ROM_PATH_MAX];
    gx_rom_entry entries[16];
    gx_rom_scan_result result;
    gx_rom_scan_status status;

    assert(root != NULL);
    join_path(nested, sizeof(nested), root, "Nested");
    join_path(deep, sizeof(deep), nested, "Deep");
    assert(mkdir(nested, 0700) == 0);
    assert(mkdir(deep, 0700) == 0);

    join_path(path, sizeof(path), root, "Sonic.bin");
    make_file(path, "rom-one");
    join_path(path, sizeof(path), root, "zeta.MD");
    make_file(path, "rom-two");
    join_path(path, sizeof(path), root, "ignore.zip");
    make_file(path, "not-supported");
    join_path(path, sizeof(path), root, "README.txt");
    make_file(path, "not-a-rom");
    join_path(path, sizeof(path), nested, "Action.gen");
    make_file(path, "rom-three");
    join_path(path, sizeof(path), deep, "Disc.chd");
    make_file(path, "rom-four");
    join_path(path, sizeof(path), root, "Folder.gen");
    assert(mkdir(path, 0700) == 0);

    status = gx_rom_catalog_scan(root, core_extensions, entries, 16U, 2U, &result);
    assert(status == GX_ROM_SCAN_OK);
    assert(result.count == 4U);
    assert(result.directories_visited == 4U);
    assert(result.unsupported_files_skipped == 2U);
    assert(!result.truncated);
    assert(strcmp(entries[0].name, "Action.gen") == 0);
    assert(strcmp(entries[1].name, "Disc.chd") == 0);
    assert(strcmp(entries[2].name, "Sonic.bin") == 0);
    assert(strcmp(entries[3].name, "zeta.MD") == 0);
    assert(entries[0].size_bytes == strlen("rom-three"));

    status = gx_rom_catalog_scan(root, core_extensions, entries, 16U, 0U, &result);
    assert(status == GX_ROM_SCAN_OK);
    assert(result.count == 2U);
    assert(result.directories_visited == 1U);

    status = gx_rom_catalog_scan(root, core_extensions, entries, 1U, 2U, &result);
    assert(status == GX_ROM_SCAN_PARTIAL);
    assert(result.count == 1U);
    assert(result.truncated);
    assert(entries[0].size_bytes > 0U);

    join_path(path, sizeof(path), deep, "Disc.chd");
    assert(unlink(path) == 0);
    join_path(path, sizeof(path), nested, "Action.gen");
    assert(unlink(path) == 0);
    join_path(path, sizeof(path), root, "Sonic.bin");
    assert(unlink(path) == 0);
    join_path(path, sizeof(path), root, "zeta.MD");
    assert(unlink(path) == 0);
    join_path(path, sizeof(path), root, "ignore.zip");
    assert(unlink(path) == 0);
    join_path(path, sizeof(path), root, "README.txt");
    assert(unlink(path) == 0);
    join_path(path, sizeof(path), root, "Folder.gen");
    assert(rmdir(path) == 0);
    assert(rmdir(deep) == 0);
    assert(rmdir(nested) == 0);
    assert(rmdir(root) == 0);
}

static void test_per_rom_sidecar_metadata(void)
{
    char root_template[] = "/tmp/gx-rom-meta-XXXXXX";
    char *root = mkdtemp(root_template);
    char rom[GX_ROM_PATH_MAX];
    char meta[GX_ROM_PATH_MAX];
    gx_rom_entry entries[4];
    gx_rom_scan_result result;

    assert(root != NULL);
    join_path(rom, sizeof(rom), root, "Sonic.bin");
    make_file(rom, "rom-data");
    {
        const int n = snprintf(meta, sizeof(meta), "%s.meta", rom);
        assert(n > 0 && (size_t)n < sizeof(meta));
    }
    make_file(meta,
        "year=1991\\n"
        "description=Blue hedgehog adventure\\n"
        "developer=Sonic Team\\n"
        "publisher=SEGA\\n"
        "genre=Platform\\n"
        "unknown=ignored\\n");
    assert(gx_rom_catalog_scan(root, core_extensions, entries, 4U, 0U, &result)
           == GX_ROM_SCAN_OK);
    assert(result.count == 1U);
    assert(strcmp(entries[0].year, "1991") == 0);
    assert(strcmp(entries[0].description, "Blue hedgehog adventure") == 0);
    assert(strcmp(entries[0].developer, "Sonic Team") == 0);
    assert(strcmp(entries[0].publisher, "SEGA") == 0);
    assert(strcmp(entries[0].genre, "Platform") == 0);
    assert(unlink(meta) == 0);
    assert(unlink(rom) == 0);
    assert(rmdir(root) == 0);
}

static void test_bad_arguments_and_missing_root(void)
{
    gx_rom_entry entries[2];
    gx_rom_scan_result result;
    gx_rom_scan_status status;

    status = gx_rom_catalog_scan(NULL, core_extensions, entries, 2U, 0U, &result);
    assert(status == GX_ROM_SCAN_INVALID_ARGUMENT);
    assert(result.count == 0U);

    status = gx_rom_catalog_scan("/no/such/gx-rom-catalog", core_extensions,
                                 entries, 2U, 0U, &result);
    assert(status == GX_ROM_SCAN_ROOT_ERROR);
    assert(result.count == 0U);

    status = gx_rom_catalog_scan("/tmp", core_extensions, entries, 0U, 0U, &result);
    assert(status == GX_ROM_SCAN_INVALID_ARGUMENT);
}

int main(void)
{
    test_recursive_catalog_and_sorting();
    test_per_rom_sidecar_metadata();
    test_bad_arguments_and_missing_root();
    puts("PASS: ROM catalog scan tests");
    return 0;
}
