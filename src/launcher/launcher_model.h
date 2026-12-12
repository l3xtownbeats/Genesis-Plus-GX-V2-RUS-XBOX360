#ifndef GX_LAUNCHER_MODEL_H
#define GX_LAUNCHER_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rom_catalog.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { GX_LAUNCHER_SEARCH_MAX = 64 };

typedef enum gx_launcher_filter {
    GX_LAUNCHER_FILTER_ALL = 0,
    GX_LAUNCHER_FILTER_RECENT,
    GX_LAUNCHER_FILTER_FAVORITES
} gx_launcher_filter;

typedef enum gx_launcher_sort {
    GX_LAUNCHER_SORT_NAME_ASC = 0,
    GX_LAUNCHER_SORT_NAME_DESC,
    GX_LAUNCHER_SORT_RECENT_FIRST,
    GX_LAUNCHER_SORT_SIZE_LARGEST
} gx_launcher_sort;

typedef enum gx_launcher_model_status {
    GX_LAUNCHER_MODEL_OK = 0,
    GX_LAUNCHER_MODEL_TRUNCATED = 1,
    GX_LAUNCHER_MODEL_INVALID_ARGUMENT = -1
} gx_launcher_model_status;

typedef struct gx_launcher_model {
    const gx_rom_entry *entries;
    bool *favorites;
    uint64_t *last_played_order;
    size_t entry_count;

    /* Caller-owned scratch/view indices; keep off the Xbox title stack. */
    size_t *view_indices;
    size_t view_capacity;
    size_t view_count;
    size_t selected_view;

    gx_launcher_filter filter;
    gx_launcher_sort sort;
    char search[GX_LAUNCHER_SEARCH_MAX];
    uint64_t play_counter;
    bool truncated;
} gx_launcher_model;

/*
 * Binds arrays owned by the host. favorites and last_played_order are one
 * element per ROM; view_indices must have room for the visible index list.
 * Metadata arrays can be persisted by the host without coupling this module
 * to a platform-specific filesystem or config format.
 */
gx_launcher_model_status gx_launcher_model_init(
    gx_launcher_model *model,
    const gx_rom_entry *entries,
    bool *favorites,
    uint64_t *last_played_order,
    size_t entry_count,
    size_t *view_indices,
    size_t view_capacity);

gx_launcher_model_status gx_launcher_model_rebuild(gx_launcher_model *model);
gx_launcher_model_status gx_launcher_model_set_filter(
    gx_launcher_model *model, gx_launcher_filter filter);
gx_launcher_model_status gx_launcher_model_set_sort(
    gx_launcher_model *model, gx_launcher_sort sort);
gx_launcher_model_status gx_launcher_model_set_search(
    gx_launcher_model *model, const char *search_text);

/* Menu navigation clamps at the first/last item; page_delta may be negative. */
void gx_launcher_model_move(gx_launcher_model *model, int delta);
void gx_launcher_model_page(gx_launcher_model *model, int page_delta, size_t page_size);

/* Actions apply to the currently selected ROM and rebuild the current view. */
gx_launcher_model_status gx_launcher_model_toggle_favorite(gx_launcher_model *model);
gx_launcher_model_status gx_launcher_model_mark_played(gx_launcher_model *model);

/* Returns NULL when the current view has no selected item. */
const gx_rom_entry *gx_launcher_model_current(const gx_launcher_model *model);
size_t gx_launcher_model_current_index(const gx_launcher_model *model);

#ifdef __cplusplus
}
#endif

#endif /* GX_LAUNCHER_MODEL_H */
