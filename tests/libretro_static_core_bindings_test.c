#include <assert.h>
#include <stdio.h>
#include <string.h>

#include <libretro.h>

#include "libretro_static_core_bindings.h"

static unsigned g_api_version = RETRO_API_VERSION;

void retro_set_environment(retro_environment_t callback) { (void)callback; }
void retro_set_video_refresh(retro_video_refresh_t callback) { (void)callback; }
void retro_set_audio_sample(retro_audio_sample_t callback) { (void)callback; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t callback) { (void)callback; }
void retro_set_input_poll(retro_input_poll_t callback) { (void)callback; }
void retro_set_input_state(retro_input_state_t callback) { (void)callback; }
void retro_init(void) {}
void retro_deinit(void) {}
unsigned retro_api_version(void) { return g_api_version; }
void retro_get_system_info(struct retro_system_info *info) { (void)info; }
void retro_get_system_av_info(struct retro_system_av_info *info) { (void)info; }
bool retro_load_game(const struct retro_game_info *game) { (void)game; return true; }
void retro_unload_game(void) {}
void retro_run(void) {}
void retro_reset(void) {}

static void test_static_symbol_binding(void)
{
    gx_libretro_core_api api;

    memset(&api, 0xA5, sizeof(api));
    assert(gx_libretro_static_core_api_bind(&api));

    assert(api.set_environment == retro_set_environment);
    assert(api.set_video_refresh == retro_set_video_refresh);
    assert(api.set_audio_sample == retro_set_audio_sample);
    assert(api.set_audio_sample_batch == retro_set_audio_sample_batch);
    assert(api.set_input_poll == retro_set_input_poll);
    assert(api.set_input_state == retro_set_input_state);
    assert(api.init == retro_init);
    assert(api.deinit == retro_deinit);
    assert(api.get_system_info == retro_get_system_info);
    assert(api.get_system_av_info == retro_get_system_av_info);
    assert(api.load_game == retro_load_game);
    assert(api.unload_game == retro_unload_game);
    assert(api.run == retro_run);
    assert(api.reset == retro_reset);
}

static void test_api_version_mismatch_clears_output(void)
{
    gx_libretro_core_api api;

    memset(&api, 0xA5, sizeof(api));
    g_api_version = RETRO_API_VERSION + 1U;
    assert(!gx_libretro_static_core_api_bind(&api));
    assert(api.set_environment == NULL);
    assert(api.set_video_refresh == NULL);
    assert(api.set_audio_sample == NULL);
    assert(api.set_audio_sample_batch == NULL);
    assert(api.set_input_poll == NULL);
    assert(api.set_input_state == NULL);
    assert(api.init == NULL);
    assert(api.deinit == NULL);
    assert(api.get_system_info == NULL);
    assert(api.get_system_av_info == NULL);
    assert(api.load_game == NULL);
    assert(api.unload_game == NULL);
    assert(api.run == NULL);
    assert(api.reset == NULL);
}

int main(void)
{
    test_static_symbol_binding();
    g_api_version = RETRO_API_VERSION;
    test_api_version_mismatch_clears_output();
    assert(!gx_libretro_static_core_api_bind(NULL));
    puts("PASS: statically linked libretro core API binding tests");
    return 0;
}
