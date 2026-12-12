#define _POSIX_C_SOURCE 200809L

#include "xsdk_storage.h"

#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static int gx_xsdk_storage_exists(void *context, const char *path)
{
    struct stat status;
    (void)context;

    if (path == NULL || path[0] == '\0') {
        errno = EINVAL;
        return -1;
    }

    if (stat(path, &status) == 0)
        return 1;

    return errno == ENOENT ? 0 : -1;
}

static int gx_xsdk_storage_read_all(void *context,
                                    const char *path,
                                    char *buffer,
                                    size_t capacity,
                                    size_t *read_bytes)
{
    FILE *file;
    size_t bytes;
    int extra;
    int result = 0;

    (void)context;
    if (path == NULL || buffer == NULL || capacity == 0U ||
        read_bytes == NULL) {
        errno = EINVAL;
        return -1;
    }

    *read_bytes = 0U;
    file = fopen(path, "rb");
    if (file == NULL)
        return -1;

    bytes = fread(buffer, 1U, capacity, file);
    if (ferror(file))
        result = -1;

    /* Reject a truncated read instead of silently parsing a partial config. */
    extra = result == 0 ? fgetc(file) : EOF;
    if (extra != EOF)
        result = -1;
    if (ferror(file))
        result = -1;

    if (fclose(file) != 0)
        result = -1;

    if (result != 0)
        return -1;

    *read_bytes = bytes;
    return 0;
}

static int gx_xsdk_storage_write_all(void *context,
                                     const char *path,
                                     const char *data,
                                     size_t data_bytes)
{
    FILE *file;
    int result = 0;
    int descriptor;

    (void)context;
    if (path == NULL || data == NULL) {
        errno = EINVAL;
        return -1;
    }

    file = fopen(path, "wb");
    if (file == NULL)
        return -1;

    if (data_bytes > 0U &&
        fwrite(data, 1U, data_bytes, file) != data_bytes)
        result = -1;

    if (fflush(file) != 0)
        result = -1;

    descriptor = fileno(file);
    if (descriptor < 0 || fsync(descriptor) != 0)
        result = -1;

    /* A rename is only attempted by the store after this close succeeds. */
    if (fclose(file) != 0)
        result = -1;

    return result;
}

static int gx_xsdk_storage_rename(void *context,
                                  const char *from,
                                  const char *to)
{
    (void)context;
    if (from == NULL || to == NULL || from[0] == '\0' || to[0] == '\0') {
        errno = EINVAL;
        return -1;
    }

    return rename(from, to) == 0 ? 0 : -1;
}

static int gx_xsdk_storage_remove(void *context, const char *path)
{
    (void)context;
    if (path == NULL || path[0] == '\0') {
        errno = EINVAL;
        return -1;
    }

    if (unlink(path) == 0)
        return 0;
    return errno == ENOENT ? 1 : -1;
}

void gx_xsdk_storage_config_file_ops(gx_config_file_ops *ops)
{
    if (ops == NULL)
        return;

    ops->context = NULL;
    ops->exists = gx_xsdk_storage_exists;
    ops->read_all = gx_xsdk_storage_read_all;
    ops->write_all = gx_xsdk_storage_write_all;
    ops->rename_file = gx_xsdk_storage_rename;
    ops->remove_file = gx_xsdk_storage_remove;
}
