#define _POSIX_C_SOURCE 200809L

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "config_store.h"

typedef struct test_fs_context {
    int rename_calls;
    int fail_rename_call;
} test_fs_context;

static int test_exists(void *opaque, const char *path)
{
    struct stat status;
    (void)opaque;
    if (stat(path, &status) == 0)
        return 1;
    return errno == ENOENT ? 0 : -1;
}

static int test_read_all(void *opaque, const char *path,
                         char *buffer, size_t capacity, size_t *read_bytes)
{
    FILE *file;
    size_t bytes;
    int extra;
    (void)opaque;

    file = fopen(path, "rb");
    if (file == NULL)
        return -1;

    bytes = fread(buffer, 1U, capacity, file);
    if (ferror(file)) {
        (void)fclose(file);
        return -1;
    }

    extra = fgetc(file);
    {
        const int close_result = fclose(file);
        if (extra != EOF || close_result != 0)
            return -1;
    }

    *read_bytes = bytes;
    return 0;
}

static int test_write_all(void *opaque, const char *path,
                          const char *data, size_t data_bytes)
{
    FILE *file;
    int result = 0;
    (void)opaque;

    file = fopen(path, "wb");
    if (file == NULL)
        return -1;
    if (fwrite(data, 1U, data_bytes, file) != data_bytes)
        result = -1;
    if (fflush(file) != 0)
        result = -1;
    if (fclose(file) != 0)
        result = -1;
    return result;
}

static int test_rename(void *opaque, const char *from, const char *to)
{
    test_fs_context *context = (test_fs_context *)opaque;
    ++context->rename_calls;
    if (context->fail_rename_call > 0 &&
        context->rename_calls == context->fail_rename_call)
        return -1;
    return rename(from, to);
}

static int test_remove(void *opaque, const char *path)
{
    (void)opaque;
    if (remove(path) == 0)
        return 0;
    return errno == ENOENT ? 1 : -1;
}

static void join_path(char *out, size_t out_capacity,
                      const char *directory, const char *file)
{
    const int written = snprintf(out, out_capacity, "%s/%s", directory, file);
    assert(written > 0 && (size_t)written < out_capacity);
}

static void test_codec_round_trip_and_checksum(void)
{
    const gx_config_pair pairs[] = {
        { "video_filter", "nearest" },
        { "launcher_favorite_1", "Sonic = Ёжик\nEdition" },
        { "rom_path", "game:\\Roms\\Sonic%2.bin" }
    };
    char encoded[4096];
    gx_config_value decoded[8];
    size_t encoded_bytes = 0U;
    size_t decoded_count = 0U;

    assert(gx_config_encode(pairs, 3U, encoded, sizeof(encoded),
                            &encoded_bytes) == GX_CONFIG_OK);
    assert(encoded_bytes > 16U);
    assert(memcmp(encoded, "GXCFG/1\n", 8U) == 0);

    assert(gx_config_decode(encoded, encoded_bytes, decoded, 8U,
                            &decoded_count) == GX_CONFIG_OK);
    assert(decoded_count == 3U);
    assert(strcmp(decoded[0].key, "video_filter") == 0);
    assert(strcmp(decoded[0].value, "nearest") == 0);
    assert(strcmp(decoded[1].value, "Sonic = Ёжик\nEdition") == 0);
    assert(strcmp(decoded[2].value, "game:\\Roms\\Sonic%2.bin") == 0);

    encoded[9] = encoded[9] == 'A' ? 'B' : 'A';
    assert(gx_config_decode(encoded, encoded_bytes, decoded, 8U,
                            &decoded_count) == GX_CONFIG_CHECKSUM_MISMATCH);
}

static void test_codec_rejects_bad_input(void)
{
    const gx_config_pair duplicate[] = {
        { "same_key", "one" }, { "same_key", "two" }
    };
    const gx_config_pair invalid_key[] = {
        { "not a key", "value" }
    };
    char encoded[256];
    size_t written = 0U;

    assert(gx_config_encode(duplicate, 2U, encoded, sizeof(encoded),
                            &written) == GX_CONFIG_DUPLICATE_KEY);
    assert(gx_config_encode(invalid_key, 1U, encoded, sizeof(encoded),
                            &written) == GX_CONFIG_INVALID_ARGUMENT);
    assert(gx_config_encode(NULL, 0U, encoded, 4U,
                            &written) == GX_CONFIG_BUFFER_TOO_SMALL);
    assert(gx_config_decode("broken", 6U, NULL, 0U,
                            &written) == GX_CONFIG_INVALID_ARGUMENT);
}

static void test_store_backup_recovery_and_rollback(void)
{
    char directory_template[] = "/tmp/gx-config-store-XXXXXX";
    char *directory = mkdtemp(directory_template);
    char main_path[GX_CONFIG_PATH_MAX];
    char backup_path[GX_CONFIG_PATH_MAX];
    char temporary_path[GX_CONFIG_PATH_MAX];
    char encode_buffer[4096];
    char verify_buffer[4096];
    char read_buffer[4096];
    char corrupt[4096];
    gx_config_value decoded[8];
    size_t decoded_count = 0U;
    test_fs_context context = { 0, 0 };
    gx_config_file_ops ops = {
        &context, test_exists, test_read_all, test_write_all,
        test_rename, test_remove
    };
    const gx_config_pair version_one[] = {
        { "region", "auto" }, { "filter", "nearest" }
    };
    const gx_config_pair version_two[] = {
        { "region", "pal" }, { "filter", "nearest" }
    };
    const gx_config_pair version_three[] = {
        { "region", "ntsc-u" }, { "filter", "linear" }
    };
    size_t read_bytes = 0U;
    FILE *file;

    assert(directory != NULL);
    join_path(main_path, sizeof(main_path), directory, "settings.cfg");
    join_path(backup_path, sizeof(backup_path), directory, "settings.cfg.bak");
    join_path(temporary_path, sizeof(temporary_path), directory, "settings.cfg.tmp");

    assert(gx_config_store_save(&ops, main_path, version_one, 2U,
        encode_buffer, sizeof(encode_buffer), verify_buffer, sizeof(verify_buffer)) ==
        GX_CONFIG_OK);
    assert(gx_config_store_load(&ops, main_path, read_buffer, sizeof(read_buffer),
        decoded, 8U, &decoded_count) == GX_CONFIG_OK);
    assert(decoded_count == 2U);
    assert(strcmp(decoded[0].value, "auto") == 0);

    assert(gx_config_store_save(&ops, main_path, version_two, 2U,
        encode_buffer, sizeof(encode_buffer), verify_buffer, sizeof(verify_buffer)) ==
        GX_CONFIG_OK);
    assert(test_exists(NULL, backup_path) == 1);
    assert(gx_config_store_load(&ops, main_path, read_buffer, sizeof(read_buffer),
        decoded, 8U, &decoded_count) == GX_CONFIG_OK);
    assert(strcmp(decoded[0].value, "pal") == 0);

    /* Fail the second rename (temp -> main); the first rename has moved main to backup. */
    context.rename_calls = 0;
    context.fail_rename_call = 2;
    assert(gx_config_store_save(&ops, main_path, version_three, 2U,
        encode_buffer, sizeof(encode_buffer), verify_buffer, sizeof(verify_buffer)) ==
        GX_CONFIG_IO_ERROR);
    context.fail_rename_call = 0;

    assert(gx_config_store_load(&ops, main_path, read_buffer, sizeof(read_buffer),
        decoded, 8U, &decoded_count) == GX_CONFIG_OK);
    assert(strcmp(decoded[0].value, "pal") == 0);
    assert(test_exists(NULL, temporary_path) == 0);

    /* A later successful commit preserves version two as the backup. */
    assert(gx_config_store_save(&ops, main_path, version_three, 2U,
        encode_buffer, sizeof(encode_buffer), verify_buffer, sizeof(verify_buffer)) ==
        GX_CONFIG_OK);

    /* Main now corrupt: load must recover the previous valid backup. */
    file = fopen(main_path, "rb");
    assert(file != NULL);
    read_bytes = fread(corrupt, 1U, sizeof(corrupt), file);
    assert(fclose(file) == 0);
    assert(read_bytes > 12U);
    corrupt[9] = corrupt[9] == 'A' ? 'B' : 'A';
    assert(test_write_all(NULL, main_path, corrupt, read_bytes) == 0);

    assert(gx_config_store_load(&ops, main_path, read_buffer, sizeof(read_buffer),
        decoded, 8U, &decoded_count) == GX_CONFIG_RECOVERED_BACKUP);
    assert(decoded_count == 2U);
    assert(strcmp(decoded[0].value, "pal") == 0);

    assert(unlink(main_path) == 0);
    assert(unlink(backup_path) == 0);
    assert(rmdir(directory) == 0);
}

int main(void)
{
    test_codec_round_trip_and_checksum();
    test_codec_rejects_bad_input();
    test_store_backup_recovery_and_rollback();
    puts("PASS: config codec and recoverable persistence tests");
    return 0;
}
