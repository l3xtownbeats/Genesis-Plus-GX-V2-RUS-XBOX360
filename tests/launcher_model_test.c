#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "launcher_model.h"

static void fill_entry(gx_rom_entry *entry, const char *name,
                       const char *path, uint64_t size)
{
    const int name_len = snprintf(entry->name, sizeof(entry->name), "%s", name);
    const int path_len = snprintf(entry->path, sizeof(entry->path), "%s", path);
    assert(name_len > 0 && (size_t)name_len < sizeof(entry->name));
    assert(path_len > 0 && (size_t)path_len < sizeof(entry->path));
    entry->size_bytes = size;
}

static void test_sort_filter_search_and_selection(void)
{
    gx_rom_entry entries[4];
    bool favorites[4] = { false, false, false, false };
    uint64_t played[4] = { 0U, 30U, 10U, 0U };
    size_t view[4];
    gx_launcher_model model;

    fill_entry(&entries[0], "Sonic.bin", "game:\\Roms\\Sonic.bin", 128U);
    fill_entry(&entries[1], "Alex Kidd.md", "game:\\Roms\\Alex Kidd.md", 64U);
    fill_entry(&entries[2], "Streets of Rage.gen", "game:\\Roms\\Streets of Rage.gen", 256U);
    fill_entry(&entries[3], "Golden Axe.bin", "game:\\Roms\\Golden Axe.bin", 192U);

    assert(gx_launcher_model_init(&model, entries, favorites, played,
                                  4U, view, 4U) == GX_LAUNCHER_MODEL_OK);
    assert(model.view_count == 4U);
    assert(strcmp(gx_launcher_model_current(&model)->name, "Alex Kidd.md") == 0);

    gx_launcher_model_move(&model, 2);
    assert(strcmp(gx_launcher_model_current(&model)->name, "Sonic.bin") == 0);

    assert(gx_launcher_model_toggle_favorite(&model) == GX_LAUNCHER_MODEL_OK);
    assert(favorites[0]);
    assert(gx_launcher_model_set_filter(&model, GX_LAUNCHER_FILTER_FAVORITES) ==
           GX_LAUNCHER_MODEL_OK);
    assert(model.view_count == 1U);
    assert(strcmp(gx_launcher_model_current(&model)->name, "Sonic.bin") == 0);

    assert(gx_launcher_model_set_filter(&model, GX_LAUNCHER_FILTER_RECENT) ==
           GX_LAUNCHER_MODEL_OK);
    assert(model.view_count == 2U);
    assert(gx_launcher_model_set_sort(&model, GX_LAUNCHER_SORT_RECENT_FIRST) ==
           GX_LAUNCHER_MODEL_OK);
    assert(strcmp(gx_launcher_model_current(&model)->name, "Alex Kidd.md") == 0);
    gx_launcher_model_move(&model, 1);
    assert(strcmp(gx_launcher_model_current(&model)->name, "Streets of Rage.gen") == 0);

    assert(gx_launcher_model_set_filter(&model, GX_LAUNCHER_FILTER_ALL) ==
           GX_LAUNCHER_MODEL_OK);
    assert(gx_launcher_model_set_search(&model, "SONIC") == GX_LAUNCHER_MODEL_OK);
    assert(model.view_count == 1U);
    assert(strcmp(gx_launcher_model_current(&model)->name, "Sonic.bin") == 0);

    assert(gx_launcher_model_set_search(&model, "") == GX_LAUNCHER_MODEL_OK);
    assert(gx_launcher_model_set_sort(&model, GX_LAUNCHER_SORT_SIZE_LARGEST) ==
           GX_LAUNCHER_MODEL_OK);
    assert(strcmp(gx_launcher_model_current(&model)->name, "Sonic.bin") == 0);

    assert(gx_launcher_model_mark_played(&model) == GX_LAUNCHER_MODEL_OK);
    assert(played[0] == 31U);
    assert(strcmp(gx_launcher_model_current(&model)->name, "Sonic.bin") == 0);

    gx_launcher_model_move(&model, 100);
    assert(strcmp(gx_launcher_model_current(&model)->name, "Alex Kidd.md") == 0);
    gx_launcher_model_page(&model, -1, 2U);
    assert(gx_launcher_model_current(&model) != NULL);
}

static void test_capacity_and_empty_views(void)
{
    gx_rom_entry entries[3];
    bool favorites[3] = { false, false, false };
    uint64_t played[3] = { 0U, 0U, 0U };
    size_t view[2];
    gx_launcher_model model;

    fill_entry(&entries[0], "A.bin", "Roms/A.bin", 1U);
    fill_entry(&entries[1], "B.bin", "Roms/B.bin", 2U);
    fill_entry(&entries[2], "C.bin", "Roms/C.bin", 3U);

    assert(gx_launcher_model_init(&model, entries, favorites, played,
                                  3U, view, 2U) == GX_LAUNCHER_MODEL_TRUNCATED);
    assert(model.view_count == 2U);
    assert(model.truncated);

    assert(gx_launcher_model_set_filter(&model, GX_LAUNCHER_FILTER_RECENT) ==
           GX_LAUNCHER_MODEL_OK);
    assert(model.view_count == 0U);
    assert(gx_launcher_model_current(&model) == NULL);

    assert(gx_launcher_model_set_search(&model, "no-match") == GX_LAUNCHER_MODEL_OK);
    assert(model.view_count == 0U);
    assert(gx_launcher_model_set_search(&model, "") == GX_LAUNCHER_MODEL_OK);
    gx_launcher_model_move(&model, 1);
    gx_launcher_model_page(&model, 1, 10U);
    assert(gx_launcher_model_current(&model) == NULL);
}

static void test_rebuild_keeps_selection_by_item(void)
{
    gx_rom_entry entries[3];
    bool favorites[3] = { false, false, false };
    uint64_t played[3] = { 0U, 0U, 0U };
    size_t view[3];
    gx_launcher_model model;

    fill_entry(&entries[0], "One.bin", "Roms/One.bin", 1U);
    fill_entry(&entries[1], "Two.bin", "Roms/Two.bin", 2U);
    fill_entry(&entries[2], "Three.bin", "Roms/Three.bin", 3U);

    assert(gx_launcher_model_init(&model, entries, favorites, played,
                                  3U, view, 3U) == GX_LAUNCHER_MODEL_OK);
    gx_launcher_model_move(&model, 1);
    assert(strcmp(gx_launcher_model_current(&model)->name, "Three.bin") == 0);

    assert(gx_launcher_model_set_sort(&model, GX_LAUNCHER_SORT_NAME_DESC) ==
           GX_LAUNCHER_MODEL_OK);
    assert(strcmp(gx_launcher_model_current(&model)->name, "Three.bin") == 0);
}

static void test_utf8_case_insensitive_search(void)
{
    gx_rom_entry entries[2];
    bool favorites[2] = { false, false };
    uint64_t played[2] = { 0U, 0U };
    size_t view[2];
    gx_launcher_model model;

    fill_entry(&entries[0], "ЁЖИК.bin", "Roms/ЁЖИК.bin", 12U);
    fill_entry(&entries[1], "АЛЬФА.gen", "Roms/АЛЬФА.gen", 24U);

    assert(gx_launcher_model_init(&model, entries, favorites, played,
                                  2U, view, 2U) == GX_LAUNCHER_MODEL_OK);
    assert(gx_launcher_model_set_search(&model, "ёжик") == GX_LAUNCHER_MODEL_OK);
    assert(model.view_count == 1U);
    assert(strcmp(gx_launcher_model_current(&model)->name, "ЁЖИК.bin") == 0);
    assert(gx_launcher_model_set_search(&model, "альфа") == GX_LAUNCHER_MODEL_OK);
    assert(model.view_count == 1U);
    assert(strcmp(gx_launcher_model_current(&model)->name, "АЛЬФА.gen") == 0);
}

int main(void)
{
    test_sort_filter_search_and_selection();
    test_capacity_and_empty_views();
    test_rebuild_keeps_selection_by_item();
    test_utf8_case_insensitive_search();
    puts("PASS: launcher model tests");
    return 0;
}
