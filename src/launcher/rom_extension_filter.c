#include "rom_extension_filter.h"

#include <stddef.h>

static char gx_ascii_lower(char value)
{
    if (value >= 'A' && value <= 'Z')
        return (char)(value - 'A' + 'a');
    return value;
}

static bool gx_extension_equal(const char *file_extension,
                               size_t file_extension_length,
                               const char *token,
                               size_t token_length)
{
    size_t i;

    if (file_extension_length == 0U ||
        file_extension_length != token_length)
        return false;

    for (i = 0U; i < file_extension_length; ++i) {
        if (gx_ascii_lower(file_extension[i]) != gx_ascii_lower(token[i]))
            return false;
    }

    return true;
}

bool gx_rom_extension_is_supported(const char *file_path,
                                   const char *valid_extensions)
{
    const char *base_name;
    const char *separator;
    const char *dot;
    const char *token;
    const char *cursor;
    size_t extension_length;

    if (file_path == NULL || valid_extensions == NULL ||
        file_path[0] == '\0' || valid_extensions[0] == '\0')
        return false;

    /* Both Xbox-style paths and host-style paths occur in test fixtures. */
    base_name = file_path;
    for (separator = file_path; *separator != '\0'; ++separator) {
        if (*separator == '/' || *separator == '\\')
            base_name = separator + 1;
    }

    dot = NULL;
    for (cursor = base_name; *cursor != '\0'; ++cursor) {
        if (*cursor == '.')
            dot = cursor;
    }

    /* Reject dotfiles, trailing dots and paths without an extension. */
    if (dot == NULL || dot == base_name || dot[1] == '\0')
        return false;

    extension_length = 0U;
    for (cursor = dot + 1; cursor[extension_length] != '\0'; ++extension_length) {
        if (cursor[extension_length] == '/' || cursor[extension_length] == '\\')
            return false;
    }

    token = valid_extensions;
    while (*token != '\0') {
        const char *raw_end = token;
        const char *token_start;
        const char *token_end;
        size_t token_length;

        while (*raw_end != '\0' && *raw_end != '|')
            ++raw_end;

        token_start = token;
        token_end = raw_end;

        /* Ignore optional ASCII spaces around tokens without accepting empties. */
        while (token_start < token_end &&
               (*token_start == ' ' || *token_start == '\t'))
            ++token_start;
        while (token_end > token_start &&
               (token_end[-1] == ' ' || token_end[-1] == '\t'))
            --token_end;

        token_length = (size_t)(token_end - token_start);
        if (gx_extension_equal(dot + 1, extension_length,
                               token_start, token_length))
            return true;

        token = (*raw_end == '|') ? raw_end + 1 : raw_end;
    }

    return false;
}
