#include "libretro_static_core_bindings.h"

#include <string.h>

bool gx_libretro_static_core_api_bind(gx_libretro_core_api *api)
{
    if (api == NULL)
        return false;

    memset(api, 0, sizeof(*api));

    if (retro_api_version() != RETRO_API_VERSION)
        return false;

    api->set_environment = retro_set_environment;
    api->set_video_refresh = retro_set_video_refresh;
    api->set_audio_sample = retro_set_audio_sample;
    api->set_audio_sample_batch = retro_set_audio_sample_batch;
    api->set_input_poll = retro_set_input_poll;
    api->set_input_state = retro_set_input_state;
    api->init = retro_init;
    api->deinit = retro_deinit;
    api->get_system_info = retro_get_system_info;
    api->get_system_av_info = retro_get_system_av_info;
    api->load_game = retro_load_game;
    api->unload_game = retro_unload_game;
    api->run = retro_run;
    api->reset = retro_reset;

    return true;
}
