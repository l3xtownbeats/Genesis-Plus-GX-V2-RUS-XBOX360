#define _POSIX_C_SOURCE 200809L

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "xsdk_persistence.h"

uint32_t XamInputGetState(uint32_t user_index, uint32_t flags,
                          INPUT_STATE *state)
{
    (void)user_index;
    (void)flags;
    if (state != NULL)
        memset(state, 0, sizeof(*state));
    return ERROR_INVALID_PARAMETER;
}

/* The workspace is intentionally static: it must never live on the title stack. */
static gx_xsdk_persistence_workspace g_workspace;
static gx_xsdk_persistence g_persistence;

static void init_host(gx_libretro_host *host)
{
    memset(host, 0, sizeof(*host));
    host->initialized = true;
    gx_video_settings_init(&host->video_settings);
    gx_xsdk_input_init(&host->input);
}

static void test_dirty_callback_does_no_io_and_explicit_save_round_trips(void)
{
    char directory_template[] = "/tmp/gx-persistence-XXXXXX";
    char *directory = mkdtemp(directory_template);
    char path[GX_CONFIG_PATH_MAX];
    char backup[GX_CONFIG_PATH_MAX];
    gx_libretro_host source_host;
    gx_libretro_host restored_host;
    FILE *file;

    assert(directory != NULL);
    assert(snprintf(path, sizeof(path), "%s/settings.cfg", directory) > 0);
    assert(snprintf(backup, sizeof(backup), "%s/settings.cfg.bak",
                    directory) > 0);

    init_host(&source_host);
    assert(gx_xsdk_persistence_init(
        &g_persistence, &source_host, path, &g_workspace));
    assert(gx_xsdk_persistence_load(&g_persistence) ==
           GX_CONFIG_NOT_FOUND);

    assert(gx_libretro_host_set_video_aspect(
        &source_host, GX_VIDEO_ASPECT_16_9));
    assert(gx_libretro_host_set_video_smoothing(&source_host, true));
    assert(gx_libretro_host_set_stick_deadzone(&source_host, 25U));

    gx_xsdk_persistence_mark_dirty(&g_persistence);
    assert(gx_xsdk_persistence_is_dirty(&g_persistence));
    assert(access(path, F_OK) != 0);

    assert(gx_xsdk_persistence_save(&g_persistence) == GX_CONFIG_OK);
    assert(!gx_xsdk_persistence_is_dirty(&g_persistence));
    assert(access(path, F_OK) == 0);

    /* A second save creates a known-good backup of the preceding version. */
    assert(gx_libretro_host_set_video_aspect(
        &source_host, GX_VIDEO_ASPECT_4_3));
    assert(gx_libretro_host_set_video_smoothing(&source_host, false));
    assert(gx_libretro_host_set_stick_deadzone(&source_host, 5U));
    gx_xsdk_persistence_mark_dirty(&g_persistence);
    assert(gx_xsdk_persistence_save(&g_persistence) == GX_CONFIG_OK);
    assert(access(backup, F_OK) == 0);

    /* Damage the current file; the backup should restore the first settings. */
    file = fopen(path, "wb");
    assert(file != NULL);
    assert(fwrite("bad", 1U, 3U, file) == 3U);
    assert(fclose(file) == 0);

    init_host(&restored_host);
    assert(gx_xsdk_persistence_init(
        &g_persistence, &restored_host, path, &g_workspace));
    assert(gx_xsdk_persistence_load(&g_persistence) ==
           GX_CONFIG_RECOVERED_BACKUP);
    assert(restored_host.video_settings.aspect == GX_VIDEO_ASPECT_16_9);
    assert(restored_host.video_settings.smoothing_enabled);
    assert(gx_libretro_host_get_stick_deadzone(&restored_host) == 25U);
    assert(!gx_xsdk_persistence_is_dirty(&g_persistence));

    assert(unlink(path) == 0);
    assert(unlink(backup) == 0);
    assert(rmdir(directory) == 0);
}

int main(void)
{
    test_dirty_callback_does_no_io_and_explicit_save_round_trips();
    puts("PASS: XSDK persistent settings controller tests");
    return 0;
}
