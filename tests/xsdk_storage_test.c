#define _POSIX_C_SOURCE 200809L

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "xsdk_storage.h"

static void join_path(char *out, size_t capacity,
                      const char *directory, const char *name)
{
    const int written = snprintf(out, capacity, "%s/%s", directory, name);
    assert(written > 0 && (size_t)written < capacity);
}

static void test_file_ops_read_write_exists_rename_remove(void)
{
    char directory_template[] = "/tmp/gx-xsdk-storage-XXXXXX";
    char *directory = mkdtemp(directory_template);
    char path_a[GX_CONFIG_PATH_MAX];
    char path_b[GX_CONFIG_PATH_MAX];
    char buffer[128];
    size_t bytes = 0U;
    const char payload[] = "Genesis Plus GX settings\n";
    gx_config_file_ops ops;

    assert(directory != NULL);
    gx_xsdk_storage_config_file_ops(&ops);
    assert(ops.exists != NULL && ops.read_all != NULL &&
           ops.write_all != NULL && ops.rename_file != NULL &&
           ops.remove_file != NULL);

    join_path(path_a, sizeof(path_a), directory, "settings.tmp");
    join_path(path_b, sizeof(path_b), directory, "settings.cfg");

    assert(ops.exists(ops.context, path_a) == 0);
    assert(ops.write_all(ops.context, path_a, payload,
                         sizeof(payload) - 1U) == 0);
    assert(ops.exists(ops.context, path_a) == 1);

    memset(buffer, 0, sizeof(buffer));
    assert(ops.read_all(ops.context, path_a, buffer, sizeof(buffer),
                        &bytes) == 0);
    assert(bytes == sizeof(payload) - 1U);
    assert(memcmp(buffer, payload, bytes) == 0);

    /* A too-small caller buffer must reject the read, not return a prefix. */
    bytes = 99U;
    assert(ops.read_all(ops.context, path_a, buffer, 4U, &bytes) == -1);
    assert(bytes == 0U);

    assert(ops.rename_file(ops.context, path_a, path_b) == 0);
    assert(ops.exists(ops.context, path_a) == 0);
    assert(ops.exists(ops.context, path_b) == 1);

    assert(ops.remove_file(ops.context, path_b) == 0);
    assert(ops.remove_file(ops.context, path_b) == 1);
    assert(ops.exists(ops.context, path_b) == 0);
    assert(rmdir(directory) == 0);
}

static void test_config_store_runs_over_xsdk_file_ops(void)
{
    char directory_template[] = "/tmp/gx-xsdk-config-XXXXXX";
    char *directory = mkdtemp(directory_template);
    char config_path[GX_CONFIG_PATH_MAX];
    char encode_buffer[2048];
    char verify_buffer[2048];
    char read_buffer[2048];
    gx_config_value values[8];
    size_t value_count = 0U;
    gx_config_pair pairs[] = {
        { "video.aspect", "4:3" },
        { "video.smoothing", "0" },
        { "input.deadzone", "10" }
    };
    gx_config_file_ops ops;

    assert(directory != NULL);
    join_path(config_path, sizeof(config_path), directory, "settings.cfg");
    gx_xsdk_storage_config_file_ops(&ops);

    assert(gx_config_store_save(&ops, config_path, pairs, 3U,
        encode_buffer, sizeof(encode_buffer),
        verify_buffer, sizeof(verify_buffer)) == GX_CONFIG_OK);

    assert(gx_config_store_load(&ops, config_path, read_buffer,
        sizeof(read_buffer), values, 8U, &value_count) == GX_CONFIG_OK);
    assert(value_count == 3U);
    assert(strcmp(values[0].key, "video.aspect") == 0);
    assert(strcmp(values[0].value, "4:3") == 0);
    assert(strcmp(values[2].key, "input.deadzone") == 0);
    assert(strcmp(values[2].value, "10") == 0);

    assert(unlink(config_path) == 0);
    {
        char backup[GX_CONFIG_PATH_MAX];
        join_path(backup, sizeof(backup), directory, "settings.cfg.bak");
        (void)unlink(backup);
    }
    assert(rmdir(directory) == 0);
}

int main(void)
{
    test_file_ops_read_write_exists_rename_remove();
    test_config_store_runs_over_xsdk_file_ops();
    puts("PASS: XSDK POSIX storage adapter tests");
    return 0;
}
