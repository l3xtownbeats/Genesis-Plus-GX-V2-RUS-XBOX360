#ifndef GX_CONFIG_STORE_H
#define GX_CONFIG_STORE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    GX_CONFIG_KEY_MAX = 96,
    GX_CONFIG_VALUE_MAX = 192,
    GX_CONFIG_MAX_PAIRS = 128,
    GX_CONFIG_PATH_MAX = 512
};

typedef struct gx_config_pair {
    const char *key;
    const char *value;
} gx_config_pair;

typedef struct gx_config_value {
    char key[GX_CONFIG_KEY_MAX];
    char value[GX_CONFIG_VALUE_MAX];
} gx_config_value;

typedef enum gx_config_status {
    GX_CONFIG_OK = 0,
    GX_CONFIG_RECOVERED_BACKUP = 1,
    GX_CONFIG_NOT_FOUND = 2,
    GX_CONFIG_INVALID_ARGUMENT = -1,
    GX_CONFIG_BUFFER_TOO_SMALL = -2,
    GX_CONFIG_INVALID_FORMAT = -3,
    GX_CONFIG_CHECKSUM_MISMATCH = -4,
    GX_CONFIG_DUPLICATE_KEY = -5,
    GX_CONFIG_IO_ERROR = -6
} gx_config_status;

/*
 * Portable versioned text format with CRC32. Output includes a final newline.
 * No dynamic allocation. Keys are ASCII [A-Za-z0-9_.-]; values are byte strings
 * (UTF-8 is preserved) with %, =, tabs and control characters escaped.
 */
gx_config_status gx_config_encode(
    const gx_config_pair *pairs, size_t pair_count,
    char *output, size_t output_capacity, size_t *written);

gx_config_status gx_config_decode(
    const char *input, size_t input_length,
    gx_config_value *values, size_t value_capacity, size_t *value_count);

/*
 * Filesystem adapter contract:
 * exists: 1=exists, 0=missing, -1=error
 * read_all/write_all/rename_file: 0=success, -1=error
 * remove_file: 0=removed, 1=not found, -1=error
 */
typedef struct gx_config_file_ops {
    void *context;
    int (*exists)(void *context, const char *path);
    int (*read_all)(void *context, const char *path,
                    char *buffer, size_t capacity, size_t *read_bytes);
    int (*write_all)(void *context, const char *path,
                     const char *data, size_t data_bytes);
    int (*rename_file)(void *context, const char *from, const char *to);
    int (*remove_file)(void *context, const char *path);
} gx_config_file_ops;

/*
 * Save through <path>.tmp, verify its bytes, move the previous good file to
 * <path>.bak, then promote the temp file. A failed promotion attempts rollback.
 * Keep caller-provided buffers off the title stack.
 */
gx_config_status gx_config_store_save(
    const gx_config_file_ops *ops, const char *path,
    const gx_config_pair *pairs, size_t pair_count,
    char *encode_buffer, size_t encode_capacity,
    char *verify_buffer, size_t verify_capacity);

/*
 * Load the primary file first; if it is missing/corrupt, try the backup.
 * RECOVERED_BACKUP tells the caller that the backup, not the primary, loaded.
 */
gx_config_status gx_config_store_load(
    const gx_config_file_ops *ops, const char *path,
    char *read_buffer, size_t read_capacity,
    gx_config_value *values, size_t value_capacity, size_t *value_count);

#ifdef __cplusplus
}
#endif

#endif /* GX_CONFIG_STORE_H */
