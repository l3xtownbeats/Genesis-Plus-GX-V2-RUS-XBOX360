#include "rom_catalog.h"

#include <dirent.h>
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

struct gx_rom_scan_context {
    const char *valid_extensions;
    gx_rom_entry *entries;
    size_t capacity;
    gx_rom_scan_result *result;
    unsigned max_depth;
    bool root_error;
};

static char gx_ascii_lower_catalog(char value)
{
    if (value >= 'A' && value <= 'Z')
        return (char)(value - 'A' + 'a');
    return value;
}

static int gx_ascii_case_compare(const char *left, const char *right)
{
    while (*left != '\0' && *right != '\0') {
        const char a = gx_ascii_lower_catalog(*left++);
        const char b = gx_ascii_lower_catalog(*right++);
        if (a != b)
            return (a < b) ? -1 : 1;
    }

    if (*left == '\0' && *right == '\0')
        return 0;
    return (*left == '\0') ? -1 : 1;
}

static int gx_rom_entry_compare(const void *left, const void *right)
{
    const gx_rom_entry *a = (const gx_rom_entry *)left;
    const gx_rom_entry *b = (const gx_rom_entry *)right;
    int name_order = gx_ascii_case_compare(a->name, b->name);

    if (name_order != 0)
        return name_order;
    return gx_ascii_case_compare(a->path, b->path);
}

static bool gx_path_join(char *destination, size_t destination_bytes,
                         const char *parent, const char *child)
{
    size_t parent_length;
    size_t child_length;
    bool has_trailing_separator;
    char separator;

    if (destination == NULL || destination_bytes == 0U ||
        parent == NULL || child == NULL)
        return false;

    parent_length = strlen(parent);
    child_length = strlen(child);
    if (parent_length == 0U || child_length == 0U)
        return false;

    has_trailing_separator =
        parent[parent_length - 1U] == '/' || parent[parent_length - 1U] == '\\';
    separator = strchr(parent, '\\') != NULL ? '\\' : '/';

    if (parent_length + (has_trailing_separator ? 0U : 1U) + child_length + 1U >
        destination_bytes)
        return false;

    memcpy(destination, parent, parent_length);
    if (!has_trailing_separator)
        destination[parent_length++] = separator;
    memcpy(destination + parent_length, child, child_length);
    destination[parent_length + child_length] = '\0';
    return true;
}

static bool gx_path_seen(const struct gx_rom_scan_context *context,
                         const char *path)
{
    size_t i;
    for (i = 0U; i < context->result->count; ++i) {
        if (gx_ascii_case_compare(context->entries[i].path, path) == 0)
            return true;
    }
    return false;
}

static void gx_copy_metadata_value(char *destination, size_t capacity,
                                    const char *value)
{
    size_t length;
    if (destination == NULL || capacity == 0U || value == NULL)
        return;
    while (*value == ' ' || *value == '\t')
        ++value;
    length = strlen(value);
    while (length > 0U &&
           (value[length - 1U] == '\r' || value[length - 1U] == '\n' ||
            value[length - 1U] == ' ' || value[length - 1U] == '\t'))
        --length;
    if (length >= capacity)
        length = capacity - 1U;
    memcpy(destination, value, length);
    destination[length] = '\0';
}

static void gx_load_sidecar_metadata(gx_rom_entry *entry)
{
    char sidecar[GX_ROM_PATH_MAX + 8U];
    char line[768];
    FILE *file;
    size_t path_length;
    unsigned lines = 0U;

    if (entry == NULL)
        return;
    path_length = strlen(entry->path);
    if (path_length + sizeof(".meta") > sizeof(sidecar))
        return;
    memcpy(sidecar, entry->path, path_length);
    memcpy(sidecar + path_length, ".meta", sizeof(".meta"));
    file = fopen(sidecar, "rb");
    if (file == NULL)
        return;

    while (lines++ < 32U && fgets(line, sizeof(line), file) != NULL) {
        char *separator = strchr(line, '=');
        char *key;
        if (separator == NULL)
            continue;
        *separator++ = '\0';
        key = line;
        while (*key == ' ' || *key == '\t')
            ++key;
        if (strcmp(key, "description") == 0)
            gx_copy_metadata_value(entry->description, sizeof(entry->description), separator);
        else if (strcmp(key, "year") == 0)
            gx_copy_metadata_value(entry->year, sizeof(entry->year), separator);
        else if (strcmp(key, "developer") == 0)
            gx_copy_metadata_value(entry->developer, sizeof(entry->developer), separator);
        else if (strcmp(key, "publisher") == 0)
            gx_copy_metadata_value(entry->publisher, sizeof(entry->publisher), separator);
        else if (strcmp(key, "genre") == 0)
            gx_copy_metadata_value(entry->genre, sizeof(entry->genre), separator);
    }
    (void)fclose(file);
}

static void gx_scan_directory(struct gx_rom_scan_context *context,
                              const char *path,
                              unsigned depth,
                              bool is_root)
{
    DIR *directory;
    struct dirent *item;

    if (context->result->truncated)
        return;

    directory = opendir(path);
    if (directory == NULL) {
        if (is_root)
            context->root_error = true;
        else
            ++context->result->path_errors;
        return;
    }

    ++context->result->directories_visited;

    while (!context->result->truncated) {
        char child_path[GX_ROM_PATH_MAX];
        errno = 0;
        item = readdir(directory);
        if (item == NULL) {
            /* POSIX distinguishes end-of-directory from an enumeration error. */
            if (errno != 0)
                ++context->result->path_errors;
            break;
        }

        struct stat status;

        if (strcmp(item->d_name, ".") == 0 || strcmp(item->d_name, "..") == 0)
            continue;

        if (!gx_path_join(child_path, sizeof(child_path), path, item->d_name)) {
            ++context->result->path_errors;
            continue;
        }

        if (stat(child_path, &status) != 0) {
            ++context->result->path_errors;
            continue;
        }

        if (S_ISDIR(status.st_mode)) {
            if (depth < context->max_depth)
                gx_scan_directory(context, child_path, depth + 1U, false);
            continue;
        }

        if (!S_ISREG(status.st_mode))
            continue;

        if (!gx_rom_extension_is_supported(child_path, context->valid_extensions)) {
            ++context->result->unsupported_files_skipped;
            continue;
        }

        if (gx_path_seen(context, child_path))
            continue;

        if (context->result->count >= context->capacity) {
            context->result->truncated = true;
            break;
        }

        {
            gx_rom_entry *entry = &context->entries[context->result->count];
            const char *name = strrchr(child_path, '/');
            const char *backslash = strrchr(child_path, '\\');
            size_t name_length;
            size_t path_length;

            if (backslash != NULL && (name == NULL || backslash > name))
                name = backslash;
            name = name != NULL ? name + 1 : child_path;

            memset(entry, 0, sizeof(*entry));
            name_length = strlen(name);
            path_length = strlen(child_path);
            if (name_length >= sizeof(entry->name) ||
                path_length >= sizeof(entry->path)) {
                ++context->result->path_errors;
                continue;
            }

            memcpy(entry->name, name, name_length + 1U);
            memcpy(entry->path, child_path, path_length + 1U);
            entry->size_bytes = status.st_size < 0 ? 0U : (uint64_t)status.st_size;
            gx_load_sidecar_metadata(entry);
            ++context->result->count;
        }
    }

    if (closedir(directory) != 0)
        ++context->result->path_errors;
}

gx_rom_scan_status gx_rom_catalog_scan(
    const char *root,
    const char *valid_extensions,
    gx_rom_entry *entries,
    size_t capacity,
    unsigned max_depth,
    gx_rom_scan_result *result)
{
    struct gx_rom_scan_context context;

    if (result == NULL)
        return GX_ROM_SCAN_INVALID_ARGUMENT;

    memset(result, 0, sizeof(*result));

    if (root == NULL || valid_extensions == NULL || entries == NULL ||
        capacity == 0U || root[0] == '\0' || valid_extensions[0] == '\0')
        return GX_ROM_SCAN_INVALID_ARGUMENT;

    context.valid_extensions = valid_extensions;
    context.entries = entries;
    context.capacity = capacity;
    context.result = result;
    context.max_depth = max_depth > GX_ROM_SCAN_MAX_DEPTH
                            ? GX_ROM_SCAN_MAX_DEPTH
                            : max_depth;
    context.root_error = false;

    gx_scan_directory(&context, root, 0U, true);

    if (context.root_error)
        return GX_ROM_SCAN_ROOT_ERROR;

    qsort(entries, result->count, sizeof(entries[0]), gx_rom_entry_compare);

    if (result->truncated || result->path_errors > 0U)
        return GX_ROM_SCAN_PARTIAL;
    return GX_ROM_SCAN_OK;
}
