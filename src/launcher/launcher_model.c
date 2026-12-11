#include "launcher_model.h"

#include <string.h>

static uint32_t gx_model_utf8_next(const unsigned char **cursor)
{
    const unsigned char *p = *cursor;
    uint32_t codepoint;
    unsigned needed;
    unsigned i;

    if (*p < 0x80U) {
        *cursor = p + 1;
        return *p;
    }

    if (*p >= 0xC2U && *p <= 0xDFU) {
        codepoint = (uint32_t)(*p & 0x1FU);
        needed = 1U;
    } else if (*p >= 0xE0U && *p <= 0xEFU) {
        codepoint = (uint32_t)(*p & 0x0FU);
        needed = 2U;
    } else if (*p >= 0xF0U && *p <= 0xF4U) {
        codepoint = (uint32_t)(*p & 0x07U);
        needed = 3U;
    } else {
        *cursor = p + 1;
        return *p;
    }

    for (i = 1U; i <= needed; ++i) {
        if ((p[i] & 0xC0U) != 0x80U) {
            *cursor = p + 1;
            return *p;
        }
        codepoint = (codepoint << 6) | (uint32_t)(p[i] & 0x3FU);
    }

    *cursor = p + needed + 1U;
    return codepoint;
}

static uint32_t gx_model_lower_codepoint(uint32_t value)
{
    if (value >= (uint32_t)'A' && value <= (uint32_t)'Z')
        return value + 0x20U;
    if (value >= 0x0410U && value <= 0x042FU)
        return value + 0x20U;
    if (value == 0x0401U)
        return 0x0451U;
    if ((value >= 0x00C0U && value <= 0x00D6U) ||
        (value >= 0x00D8U && value <= 0x00DEU))
        return value + 0x20U;
    return value;
}

static int gx_model_compare_text(const char *left, const char *right)
{
    const unsigned char *a = (const unsigned char *)left;
    const unsigned char *b = (const unsigned char *)right;

    while (*a != 0U && *b != 0U) {
        const uint32_t ca = gx_model_lower_codepoint(gx_model_utf8_next(&a));
        const uint32_t cb = gx_model_lower_codepoint(gx_model_utf8_next(&b));
        if (ca != cb)
            return ca < cb ? -1 : 1;
    }

    if (*a == 0U && *b == 0U)
        return 0;
    return *a == 0U ? -1 : 1;
}

static bool gx_model_contains(const char *text, const char *needle)
{
    const unsigned char *start;

    if (needle[0] == '\0')
        return true;

    for (start = (const unsigned char *)text; *start != 0U; ++start) {
        const unsigned char *a;
        const unsigned char *b;
        bool match = true;

        if ((*start & 0xC0U) == 0x80U)
            continue;
        a = start;
        b = (const unsigned char *)needle;

        while (*b != 0U) {
            const uint32_t ca = gx_model_lower_codepoint(gx_model_utf8_next(&a));
            const uint32_t cb = gx_model_lower_codepoint(gx_model_utf8_next(&b));
            if (ca != cb) {
                match = false;
                break;
            }
        }
        if (match)
            return true;
    }

    return false;
}

static bool gx_model_matches(const gx_launcher_model *model, size_t index)
{
    const gx_rom_entry *entry = &model->entries[index];

    switch (model->filter) {
    case GX_LAUNCHER_FILTER_ALL:
        break;
    case GX_LAUNCHER_FILTER_RECENT:
        if (model->last_played_order[index] == 0U)
            return false;
        break;
    case GX_LAUNCHER_FILTER_FAVORITES:
        if (!model->favorites[index])
            return false;
        break;
    default:
        return false;
    }

    return gx_model_contains(entry->name, model->search) ||
           gx_model_contains(entry->path, model->search);
}

/* Negative means a must appear before b in the current view. */
static int gx_model_compare_indices(const gx_launcher_model *model,
                                    size_t a_index, size_t b_index)
{
    const gx_rom_entry *a = &model->entries[a_index];
    const gx_rom_entry *b = &model->entries[b_index];
    int order = 0;

    switch (model->sort) {
    case GX_LAUNCHER_SORT_NAME_DESC:
        order = gx_model_compare_text(b->name, a->name);
        break;
    case GX_LAUNCHER_SORT_RECENT_FIRST:
        if (model->last_played_order[a_index] > model->last_played_order[b_index])
            order = -1;
        else if (model->last_played_order[a_index] < model->last_played_order[b_index])
            order = 1;
        break;
    case GX_LAUNCHER_SORT_SIZE_LARGEST:
        if (a->size_bytes > b->size_bytes)
            order = -1;
        else if (a->size_bytes < b->size_bytes)
            order = 1;
        break;
    case GX_LAUNCHER_SORT_NAME_ASC:
    default:
        order = gx_model_compare_text(a->name, b->name);
        break;
    }

    if (order != 0)
        return order;
    return gx_model_compare_text(a->path, b->path);
}

static void gx_model_swap(size_t *a, size_t *b)
{
    const size_t temporary = *a;
    *a = *b;
    *b = temporary;
}

/* In-place heapsort: O(n log n), no allocator and no global qsort context. */
static void gx_model_sift_down(gx_launcher_model *model,
                               size_t root, size_t end)
{
    while (root <= (end - 1U) / 2U) {
        size_t child = root * 2U + 1U;

        if (child >= end)
            return;
        if (child + 1U < end &&
            gx_model_compare_indices(model,
                model->view_indices[child],
                model->view_indices[child + 1U]) < 0)
            ++child;

        if (gx_model_compare_indices(model,
                model->view_indices[root],
                model->view_indices[child]) < 0) {
            gx_model_swap(&model->view_indices[root], &model->view_indices[child]);
            root = child;
        } else {
            return;
        }
    }
}

static void gx_model_sort(gx_launcher_model *model)
{
    size_t start;
    size_t end;

    if (model->view_count < 2U)
        return;

    start = model->view_count / 2U;
    while (start > 0U) {
        --start;
        gx_model_sift_down(model, start, model->view_count);
    }

    end = model->view_count;
    while (end > 1U) {
        gx_model_swap(&model->view_indices[0], &model->view_indices[end - 1U]);
        --end;
        gx_model_sift_down(model, 0U, end);
    }
}

static void gx_model_preserve_selection(gx_launcher_model *model,
                                        size_t previous_index,
                                        bool had_previous)
{
    size_t i;

    if (model->view_count == 0U) {
        model->selected_view = 0U;
        return;
    }

    if (had_previous) {
        for (i = 0U; i < model->view_count; ++i) {
            if (model->view_indices[i] == previous_index) {
                model->selected_view = i;
                return;
            }
        }
    }

    if (model->selected_view >= model->view_count)
        model->selected_view = model->view_count - 1U;
}

gx_launcher_model_status gx_launcher_model_init(
    gx_launcher_model *model,
    const gx_rom_entry *entries,
    bool *favorites,
    uint64_t *last_played_order,
    size_t entry_count,
    size_t *view_indices,
    size_t view_capacity)
{
    size_t i;

    if (model == NULL || (entry_count > 0U &&
        (entries == NULL || favorites == NULL || last_played_order == NULL)) ||
        (view_capacity > 0U && view_indices == NULL))
        return GX_LAUNCHER_MODEL_INVALID_ARGUMENT;

    memset(model, 0, sizeof(*model));
    model->entries = entries;
    model->favorites = favorites;
    model->last_played_order = last_played_order;
    model->entry_count = entry_count;
    model->view_indices = view_indices;
    model->view_capacity = view_capacity;
    model->filter = GX_LAUNCHER_FILTER_ALL;
    model->sort = GX_LAUNCHER_SORT_NAME_ASC;

    for (i = 0U; i < entry_count; ++i) {
        if (last_played_order[i] > model->play_counter)
            model->play_counter = last_played_order[i];
    }

    return gx_launcher_model_rebuild(model);
}

gx_launcher_model_status gx_launcher_model_rebuild(gx_launcher_model *model)
{
    size_t previous_index = 0U;
    bool had_previous = false;
    size_t i;

    if (model == NULL || (model->entry_count > 0U &&
        (model->entries == NULL || model->favorites == NULL ||
         model->last_played_order == NULL)) ||
        (model->view_capacity > 0U && model->view_indices == NULL))
        return GX_LAUNCHER_MODEL_INVALID_ARGUMENT;

    if (model->view_count > 0U && model->selected_view < model->view_count) {
        previous_index = model->view_indices[model->selected_view];
        had_previous = true;
    }

    model->view_count = 0U;
    model->truncated = false;

    for (i = 0U; i < model->entry_count; ++i) {
        if (!gx_model_matches(model, i))
            continue;
        if (model->view_count >= model->view_capacity) {
            model->truncated = true;
            break;
        }
        model->view_indices[model->view_count++] = i;
    }

    gx_model_sort(model);
    gx_model_preserve_selection(model, previous_index, had_previous);

    return model->truncated ? GX_LAUNCHER_MODEL_TRUNCATED
                            : GX_LAUNCHER_MODEL_OK;
}

gx_launcher_model_status gx_launcher_model_set_filter(
    gx_launcher_model *model, gx_launcher_filter filter)
{
    if (model == NULL || filter < GX_LAUNCHER_FILTER_ALL ||
        filter > GX_LAUNCHER_FILTER_FAVORITES)
        return GX_LAUNCHER_MODEL_INVALID_ARGUMENT;
    model->filter = filter;
    return gx_launcher_model_rebuild(model);
}

gx_launcher_model_status gx_launcher_model_set_sort(
    gx_launcher_model *model, gx_launcher_sort sort)
{
    if (model == NULL || sort < GX_LAUNCHER_SORT_NAME_ASC ||
        sort > GX_LAUNCHER_SORT_SIZE_LARGEST)
        return GX_LAUNCHER_MODEL_INVALID_ARGUMENT;
    model->sort = sort;
    return gx_launcher_model_rebuild(model);
}

gx_launcher_model_status gx_launcher_model_set_search(
    gx_launcher_model *model, const char *search_text)
{
    size_t length;

    if (model == NULL || search_text == NULL)
        return GX_LAUNCHER_MODEL_INVALID_ARGUMENT;

    length = strlen(search_text);
    if (length >= sizeof(model->search))
        length = sizeof(model->search) - 1U;
    memcpy(model->search, search_text, length);
    model->search[length] = '\0';

    return gx_launcher_model_rebuild(model);
}

void gx_launcher_model_move(gx_launcher_model *model, int delta)
{
    if (model == NULL || model->view_count == 0U || delta == 0)
        return;

    if (delta < 0) {
        const size_t amount = (size_t)(-(delta + 1)) + 1U;
        model->selected_view = amount > model->selected_view
            ? 0U : model->selected_view - amount;
    } else {
        const size_t amount = (size_t)delta;
        const size_t last = model->view_count - 1U;
        model->selected_view = amount > last - model->selected_view
            ? last : model->selected_view + amount;
    }
}

void gx_launcher_model_page(gx_launcher_model *model, int page_delta, size_t page_size)
{
    size_t movement;

    if (model == NULL || model->view_count == 0U || page_delta == 0 || page_size == 0U)
        return;

    if (page_delta < 0) {
        movement = (size_t)(-(page_delta + 1)) + 1U;
        if (movement > SIZE_MAX / page_size)
            movement = SIZE_MAX;
        else
            movement *= page_size;
        gx_launcher_model_move(model, movement > (size_t)INT32_MAX
            ? INT32_MIN : -(int)movement);
    } else {
        movement = (size_t)page_delta;
        if (movement > SIZE_MAX / page_size)
            movement = SIZE_MAX;
        else
            movement *= page_size;
        gx_launcher_model_move(model, movement > (size_t)INT32_MAX
            ? INT32_MAX : (int)movement);
    }
}

gx_launcher_model_status gx_launcher_model_toggle_favorite(gx_launcher_model *model)
{
    const size_t index = gx_launcher_model_current_index(model);
    if (model == NULL || index >= model->entry_count)
        return GX_LAUNCHER_MODEL_INVALID_ARGUMENT;

    model->favorites[index] = !model->favorites[index];
    return gx_launcher_model_rebuild(model);
}

gx_launcher_model_status gx_launcher_model_mark_played(gx_launcher_model *model)
{
    const size_t index = gx_launcher_model_current_index(model);
    if (model == NULL || index >= model->entry_count)
        return GX_LAUNCHER_MODEL_INVALID_ARGUMENT;

    if (model->play_counter < UINT64_MAX)
        ++model->play_counter;
    model->last_played_order[index] = model->play_counter;
    return gx_launcher_model_rebuild(model);
}

const gx_rom_entry *gx_launcher_model_current(const gx_launcher_model *model)
{
    const size_t index = gx_launcher_model_current_index(model);
    if (model == NULL || index >= model->entry_count)
        return NULL;
    return &model->entries[index];
}

size_t gx_launcher_model_current_index(const gx_launcher_model *model)
{
    if (model == NULL || model->view_count == 0U ||
        model->selected_view >= model->view_count)
        return SIZE_MAX;
    return model->view_indices[model->selected_view];
}

#ifdef __cplusplus
}
#endif

#endif /* GX_LAUNCHER_MODEL_H */
