#include "launcher_state_store.h"

#include <stdio.h>
#include <string.h>

static uint64_t gx_state_hash_bytes(uint64_t hash, const unsigned char *data,
                                    size_t length)
{
    size_t i;
    for (i = 0U; i < length; ++i) {
        hash ^= data[i];
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

uint64_t gx_launcher_state_path_key(const char *path)
{
    static const unsigned char prefix[] = "GXROM-PATH-V1:";
    uint64_t hash = UINT64_C(14695981039346656037);
    if (path == NULL)
        return 0U;
    hash = gx_state_hash_bytes(hash, prefix, sizeof(prefix) - 1U);
    return gx_state_hash_bytes(hash, (const unsigned char *)path, strlen(path));
}

bool gx_launcher_state_encode(const gx_rom_entry *entries,
                              const bool *favorites,
                              const uint64_t *last_played,
                              size_t count,
                              char *buffer, size_t capacity,
                              size_t *written)
{
    size_t offset = 0U;
    size_t i;
    uint64_t checksum = UINT64_C(14695981039346656037);
    int n;

    if (written != NULL)
        *written = 0U;
    if (buffer == NULL || capacity < 32U || written == NULL ||
        (count > 0U && (entries == NULL || favorites == NULL ||
                        last_played == NULL)))
        return false;

    n = snprintf(buffer, capacity, "GXLAUNCHER_STATE_V1\n");
    if (n < 0 || (size_t)n >= capacity)
        return false;
    offset = (size_t)n;

    for (i = 0U; i < count; ++i) {
        n = snprintf(buffer + offset, capacity - offset,
                     "R %016llx %u %llu\n",
                     (unsigned long long)gx_launcher_state_path_key(entries[i].path),
                     favorites[i] ? 1U : 0U,
                     (unsigned long long)last_played[i]);
        if (n < 0 || (size_t)n >= capacity - offset)
            return false;
        checksum = gx_state_hash_bytes(checksum,
            (const unsigned char *)buffer + offset, (size_t)n);
        offset += (size_t)n;
    }

    n = snprintf(buffer + offset, capacity - offset,
                 "C %016llx\n", (unsigned long long)checksum);
    if (n < 0 || (size_t)n >= capacity - offset)
        return false;
    offset += (size_t)n;
    *written = offset;
    return true;
}

static bool gx_state_parse_hex16(const char *text, uint64_t *value)
{
    unsigned i;
    uint64_t result = 0U;
    if (text == NULL || value == NULL)
        return false;
    for (i = 0U; i < 16U; ++i) {
        unsigned digit;
        const char ch = text[i];
        if (ch >= '0' && ch <= '9')
            digit = (unsigned)(ch - '0');
        else if (ch >= 'a' && ch <= 'f')
            digit = (unsigned)(ch - 'a') + 10U;
        else if (ch >= 'A' && ch <= 'F')
            digit = (unsigned)(ch - 'A') + 10U;
        else
            return false;
        result = (result << 4) | digit;
    }
    *value = result;
    return true;
}

static bool gx_state_validate(const char *buffer, size_t length,
                              size_t *records_end)
{
    const char *cursor;
    const char *end;
    uint64_t checksum = UINT64_C(14695981039346656037);
    uint64_t stored_checksum;

    if (buffer == NULL || length < sizeof("GXLAUNCHER_STATE_V1\\n") - 1U ||
        memcmp(buffer, "GXLAUNCHER_STATE_V1\\n",
               sizeof("GXLAUNCHER_STATE_V1\\n") - 1U) != 0)
        return false;

    cursor = buffer + sizeof("GXLAUNCHER_STATE_V1\\n") - 1U;
    end = buffer + length;
    while (cursor < end) {
        const char *line_end = (const char *)memchr(cursor, '\\n',
                                                    (size_t)(end - cursor));
        size_t line_length;
        if (line_end == NULL)
            return false;
        line_length = (size_t)(line_end - cursor) + 1U;

        if (line_length == 19U && cursor[0] == 'C' && cursor[1] == ' ') {
            if (!gx_state_parse_hex16(cursor + 2, &stored_checksum) ||
                stored_checksum != checksum || line_end + 1 != end)
                return false;
            if (records_end != NULL)
                *records_end = (size_t)(cursor - buffer);
            return true;
        }

        if (line_length < 23U || cursor[0] != 'R' || cursor[1] != ' ')
            return false;
        {
            uint64_t key;
            unsigned favorite;
            unsigned long long played;
            int consumed = 0;
            if (!gx_state_parse_hex16(cursor + 2, &key) ||
                sscanf(cursor + 18, " %u %llu%n", &favorite, &played,
                       &consumed) != 2 || favorite > 1U ||
                (size_t)consumed != line_length - 19U)
                return false;
        }
        checksum = gx_state_hash_bytes(checksum,
            (const unsigned char *)cursor, line_length);
        cursor = line_end + 1;
    }
    return false;
}

bool gx_launcher_state_decode(const char *buffer, size_t length,
                              const gx_rom_entry *entries,
                              bool *favorites, uint64_t *last_played,
                              size_t count)
{
    const char *cursor;
    size_t records_end = 0U;

    if ((count > 0U &&
         (entries == NULL || favorites == NULL || last_played == NULL)) ||
        !gx_state_validate(buffer, length, &records_end))
        return false;

    cursor = buffer + sizeof("GXLAUNCHER_STATE_V1\\n") - 1U;
    while ((size_t)(cursor - buffer) < records_end) {
        uint64_t key;
        unsigned favorite;
        unsigned long long played;
        int consumed = 0;
        size_t i;
        if (!gx_state_parse_hex16(cursor + 2, &key) ||
            sscanf(cursor + 18, " %u %llu%n", &favorite, &played,
                   &consumed) != 2)
            return false;

        for (i = 0U; i < count; ++i) {
            if (gx_launcher_state_path_key(entries[i].path) == key) {
                favorites[i] = favorite != 0U;
                last_played[i] = (uint64_t)played;
            }
        }
        cursor = strchr(cursor, '\\n') + 1;
    }
    return true;
}
