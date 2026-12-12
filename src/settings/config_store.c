#include "config_store.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define GX_CONFIG_HEADER "GXCFG/1\n"
#define GX_CONFIG_HEADER_BYTES (sizeof(GX_CONFIG_HEADER) - 1U)
#define GX_CONFIG_FOOTER_BYTES 15U

static uint32_t gx_crc32(const char *data, size_t length)
{
    uint32_t crc = 0xFFFFFFFFU;
    size_t i;

    for (i = 0U; i < length; ++i) {
        unsigned bit;
        crc ^= (uint8_t)data[i];
        for (bit = 0U; bit < 8U; ++bit)
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xEDB88320U : 0U);
    }

    return crc ^ 0xFFFFFFFFU;
}

static bool gx_key_char_valid(unsigned char value)
{
    return (value >= 'A' && value <= 'Z') ||
           (value >= 'a' && value <= 'z') ||
           (value >= '0' && value <= '9') ||
           value == '_' || value == '-' || value == '.';
}

static bool gx_append_char(char *output, size_t capacity,
                           size_t *length, char value)
{
    if (*length >= capacity)
        return false;
    output[(*length)++] = value;
    return true;
}

static bool gx_append_hex_escape(char *output, size_t capacity,
                                 size_t *length, unsigned char value)
{
    static const char digits[] = "0123456789ABCDEF";
    return gx_append_char(output, capacity, length, '%') &&
           gx_append_char(output, capacity, length, digits[value >> 4]) &&
           gx_append_char(output, capacity, length, digits[value & 0x0FU]);
}

static bool gx_encode_field(char *output, size_t capacity,
                            size_t *length, const char *value)
{
    const unsigned char *cursor = (const unsigned char *)value;

    while (*cursor != 0U) {
        const unsigned char byte = *cursor++;
        if (byte == '%' || byte == '=' || byte == '\n' || byte == '\r' ||
            byte == '\t' || byte < 0x20U || byte == 0x7FU) {
            if (!gx_append_hex_escape(output, capacity, length, byte))
                return false;
        } else if (!gx_append_char(output, capacity, length, (char)byte)) {
            return false;
        }
    }

    return true;
}

static int gx_hex_value(char value)
{
    if (value >= '0' && value <= '9')
        return value - '0';
    if (value >= 'A' && value <= 'F')
        return value - 'A' + 10;
    if (value >= 'a' && value <= 'f')
        return value - 'a' + 10;
    return -1;
}

static bool gx_decode_field(const char *input, size_t length,
                            char *output, size_t capacity)
{
    size_t source = 0U;
    size_t destination = 0U;

    if (capacity == 0U)
        return false;

    while (source < length) {
        unsigned char byte = (unsigned char)input[source++];

        if (byte == '%') {
            int high;
            int low;

            if (source + 1U >= length)
                return false;

            high = gx_hex_value(input[source]);
            low = gx_hex_value(input[source + 1U]);
            if (high < 0 || low < 0)
                return false;

            byte = (unsigned char)((high << 4) | low);
            source += 2U;
            if (byte == 0U)
                return false;
        } else if (byte < 0x20U || byte == 0x7FU) {
            return false;
        }

        if (destination + 1U >= capacity)
            return false;

        output[destination++] = (char)byte;
    }

    output[destination] = '\0';
    return true;
}

static bool gx_key_valid(const char *key)
{
    const unsigned char *cursor = (const unsigned char *)key;
    if (cursor == NULL || *cursor == 0U)
        return false;

    while (*cursor != 0U) {
        if (!gx_key_char_valid(*cursor))
            return false;
        ++cursor;
    }

    return true;
}

static bool gx_path_suffix(char *output, size_t capacity,
                           const char *path, const char *suffix)
{
    const size_t path_length = strlen(path);
    const size_t suffix_length = strlen(suffix);

    if (path_length + suffix_length + 1U > capacity)
        return false;

    memcpy(output, path, path_length);
    memcpy(output + path_length, suffix, suffix_length + 1U);
    return true;
}

gx_config_status gx_config_encode(
    const gx_config_pair *pairs, size_t pair_count,
    char *output, size_t output_capacity, size_t *written)
{
    size_t length = 0U;
    size_t i;
    uint32_t checksum;
    char footer[GX_CONFIG_FOOTER_BYTES + 1U];
    int footer_length;

    if (written != NULL)
        *written = 0U;

    if (output == NULL || written == NULL ||
        (pair_count > 0U && pairs == NULL) ||
        pair_count > GX_CONFIG_MAX_PAIRS)
        return GX_CONFIG_INVALID_ARGUMENT;

    if (GX_CONFIG_HEADER_BYTES > output_capacity)
        return GX_CONFIG_BUFFER_TOO_SMALL;

    memcpy(output, GX_CONFIG_HEADER, GX_CONFIG_HEADER_BYTES);
    length = GX_CONFIG_HEADER_BYTES;

    for (i = 0U; i < pair_count; ++i) {
        size_t j;

        if (pairs[i].key == NULL || pairs[i].value == NULL ||
            !gx_key_valid(pairs[i].key))
            return GX_CONFIG_INVALID_ARGUMENT;

        if (strlen(pairs[i].key) >= GX_CONFIG_KEY_MAX ||
            strlen(pairs[i].value) >= GX_CONFIG_VALUE_MAX)
            return GX_CONFIG_INVALID_ARGUMENT;

        for (j = 0U; j < i; ++j) {
            if (strcmp(pairs[j].key, pairs[i].key) == 0)
                return GX_CONFIG_DUPLICATE_KEY;
        }

        if (!gx_encode_field(output, output_capacity, &length, pairs[i].key) ||
            !gx_append_char(output, output_capacity, &length, '=') ||
            !gx_encode_field(output, output_capacity, &length, pairs[i].value) ||
            !gx_append_char(output, output_capacity, &length, '\n'))
            return GX_CONFIG_BUFFER_TOO_SMALL;
    }

    checksum = gx_crc32(output, length);
    footer_length = snprintf(footer, sizeof(footer), "CRC32=%08X\n",
                             (unsigned)checksum);
    if (footer_length != (int)GX_CONFIG_FOOTER_BYTES)
        return GX_CONFIG_INVALID_FORMAT;

    if (length + GX_CONFIG_FOOTER_BYTES > output_capacity)
        return GX_CONFIG_BUFFER_TOO_SMALL;

    memcpy(output + length, footer, GX_CONFIG_FOOTER_BYTES);
    length += GX_CONFIG_FOOTER_BYTES;
    *written = length;
    return GX_CONFIG_OK;
}

gx_config_status gx_config_decode(
    const char *input, size_t input_length,
    gx_config_value *values, size_t value_capacity, size_t *value_count)
{
    size_t footer_start;
    size_t line_start;
    size_t i;
    unsigned expected_crc = 0U;
    uint32_t actual_crc;

    if (value_count != NULL)
        *value_count = 0U;

    if (input == NULL || value_count == NULL ||
        (value_capacity > 0U && values == NULL) ||
        input_length < GX_CONFIG_HEADER_BYTES + GX_CONFIG_FOOTER_BYTES)
        return GX_CONFIG_INVALID_ARGUMENT;

    if (memcmp(input, GX_CONFIG_HEADER, GX_CONFIG_HEADER_BYTES) != 0)
        return GX_CONFIG_INVALID_FORMAT;

    if (input[input_length - 1U] != '\n')
        return GX_CONFIG_INVALID_FORMAT;

    footer_start = input_length - GX_CONFIG_FOOTER_BYTES;
    if (memcmp(input + footer_start, "CRC32=", 6U) != 0)
        return GX_CONFIG_INVALID_FORMAT;

    for (i = 0U; i < 8U; ++i) {
        const int digit = gx_hex_value(input[footer_start + 6U + i]);
        if (digit < 0)
            return GX_CONFIG_INVALID_FORMAT;
        expected_crc = (expected_crc << 4) | (unsigned)digit;
    }

    actual_crc = gx_crc32(input, footer_start);
    if (actual_crc != (uint32_t)expected_crc)
        return GX_CONFIG_CHECKSUM_MISMATCH;

    line_start = GX_CONFIG_HEADER_BYTES;
    while (line_start < footer_start) {
        size_t line_end = line_start;
        size_t equal_at = SIZE_MAX;
        gx_config_value *entry;
        size_t j;

        while (line_end < footer_start && input[line_end] != '\n') {
            if (input[line_end] == '=' && equal_at == SIZE_MAX)
                equal_at = line_end;
            ++line_end;
        }

        if (line_end == footer_start || equal_at == SIZE_MAX ||
            equal_at == line_start || equal_at + 1U >= line_end)
            return GX_CONFIG_INVALID_FORMAT;

        if (*value_count >= value_capacity ||
            *value_count >= GX_CONFIG_MAX_PAIRS)
            return GX_CONFIG_BUFFER_TOO_SMALL;

        entry = &values[*value_count];
        if (!gx_decode_field(input + line_start, equal_at - line_start,
                             entry->key, sizeof(entry->key)) ||
            !gx_decode_field(input + equal_at + 1U,
                             line_end - equal_at - 1U,
                             entry->value, sizeof(entry->value)) ||
            !gx_key_valid(entry->key))
            return GX_CONFIG_INVALID_FORMAT;

        for (j = 0U; j < *value_count; ++j) {
            if (strcmp(values[j].key, entry->key) == 0)
                return GX_CONFIG_DUPLICATE_KEY;
        }

        ++(*value_count);
        line_start = line_end + 1U;
    }

    return GX_CONFIG_OK;
}

gx_config_status gx_config_store_save(
    const gx_config_file_ops *ops, const char *path,
    const gx_config_pair *pairs, size_t pair_count,
    char *encode_buffer, size_t encode_capacity,
    char *verify_buffer, size_t verify_capacity)
{
    char temporary_path[GX_CONFIG_PATH_MAX];
    char backup_path[GX_CONFIG_PATH_MAX];
    size_t encoded_bytes = 0U;
    size_t verified_bytes = 0U;
    int main_exists;
    bool had_main = false;
    gx_config_status status;

    if (ops == NULL || path == NULL || path[0] == '\0' ||
        ops->exists == NULL || ops->read_all == NULL ||
        ops->write_all == NULL || ops->rename_file == NULL ||
        ops->remove_file == NULL || encode_buffer == NULL ||
        verify_buffer == NULL)
        return GX_CONFIG_INVALID_ARGUMENT;

    if (!gx_path_suffix(temporary_path, sizeof(temporary_path), path, ".tmp") ||
        !gx_path_suffix(backup_path, sizeof(backup_path), path, ".bak"))
        return GX_CONFIG_INVALID_ARGUMENT;

    status = gx_config_encode(pairs, pair_count, encode_buffer,
                              encode_capacity, &encoded_bytes);
    if (status != GX_CONFIG_OK)
        return status;

    if (ops->write_all(ops->context, temporary_path,
                       encode_buffer, encoded_bytes) != 0)
        return GX_CONFIG_IO_ERROR;

    if (ops->read_all(ops->context, temporary_path, verify_buffer,
                      verify_capacity, &verified_bytes) != 0 ||
        verified_bytes != encoded_bytes ||
        memcmp(encode_buffer, verify_buffer, encoded_bytes) != 0) {
        (void)ops->remove_file(ops->context, temporary_path);
        return GX_CONFIG_IO_ERROR;
    }

    main_exists = ops->exists(ops->context, path);
    if (main_exists < 0) {
        (void)ops->remove_file(ops->context, temporary_path);
        return GX_CONFIG_IO_ERROR;
    }

    if (main_exists == 1) {
        if (ops->remove_file(ops->context, backup_path) < 0 ||
            ops->rename_file(ops->context, path, backup_path) != 0) {
            (void)ops->remove_file(ops->context, temporary_path);
            return GX_CONFIG_IO_ERROR;
        }
        had_main = true;
    }

    if (ops->rename_file(ops->context, temporary_path, path) != 0) {
        if (had_main)
            (void)ops->rename_file(ops->context, backup_path, path);
        (void)ops->remove_file(ops->context, temporary_path);
        return GX_CONFIG_IO_ERROR;
    }

    return GX_CONFIG_OK;
}

static gx_config_status gx_config_store_load_one(
    const gx_config_file_ops *ops, const char *path,
    char *read_buffer, size_t read_capacity,
    gx_config_value *values, size_t value_capacity, size_t *value_count)
{
    size_t read_bytes = 0U;

    if (ops->read_all(ops->context, path, read_buffer,
                      read_capacity, &read_bytes) != 0)
        return GX_CONFIG_IO_ERROR;

    return gx_config_decode(read_buffer, read_bytes,
                            values, value_capacity, value_count);
}

gx_config_status gx_config_store_load(
    const gx_config_file_ops *ops, const char *path,
    char *read_buffer, size_t read_capacity,
    gx_config_value *values, size_t value_capacity, size_t *value_count)
{
    char backup_path[GX_CONFIG_PATH_MAX];
    int main_exists;
    int backup_exists;
    gx_config_status main_status = GX_CONFIG_NOT_FOUND;
    gx_config_status backup_status;

    if (value_count != NULL)
        *value_count = 0U;

    if (ops == NULL || path == NULL || read_buffer == NULL ||
        value_count == NULL || (value_capacity > 0U && values == NULL) ||
        ops->exists == NULL || ops->read_all == NULL)
        return GX_CONFIG_INVALID_ARGUMENT;

    if (!gx_path_suffix(backup_path, sizeof(backup_path), path, ".bak"))
        return GX_CONFIG_INVALID_ARGUMENT;

    main_exists = ops->exists(ops->context, path);
    if (main_exists < 0)
        return GX_CONFIG_IO_ERROR;

    if (main_exists == 1) {
        main_status = gx_config_store_load_one(
            ops, path, read_buffer, read_capacity,
            values, value_capacity, value_count);
        if (main_status == GX_CONFIG_OK)
            return GX_CONFIG_OK;
        *value_count = 0U;
    }

    backup_exists = ops->exists(ops->context, backup_path);
    if (backup_exists < 0)
        return GX_CONFIG_IO_ERROR;
    if (backup_exists == 0)
        return main_exists == 0 ? GX_CONFIG_NOT_FOUND : main_status;

    backup_status = gx_config_store_load_one(
        ops, backup_path, read_buffer, read_capacity,
        values, value_capacity, value_count);
    if (backup_status == GX_CONFIG_OK)
        return GX_CONFIG_RECOVERED_BACKUP;

    *value_count = 0U;
    return backup_status;
}
