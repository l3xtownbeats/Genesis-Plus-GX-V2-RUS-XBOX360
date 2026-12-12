#ifndef GX_XBOX360_VIDEO_OUTPUT_HPP
#define GX_XBOX360_VIDEO_OUTPUT_HPP

#include <cstddef>
#include <cstdint>

#include <libretro.h>
#include <xsdk/texture.h>
#include <xsdk/shader.h>

#include "video_settings.h"

struct ImVec2;

enum GxShaderProfile : unsigned {
    GX_SHADER_PROFILE_PIXEL_PERFECT = 0U,
    GX_SHADER_PROFILE_SHARP_BILINEAR,
    GX_SHADER_PROFILE_BILINEAR,
    GX_SHADER_PROFILE_CRT,
    GX_SHADER_PROFILE_CRT_APERTURE,
    GX_SHADER_PROFILE_LCD_GRID,
    GX_SHADER_PROFILE_CRT_LOTTES,
    GX_SHADER_PROFILE_CRT_APERTURE_LITE,
    GX_SHADER_PROFILE_LCD_HANDHELD,
    GX_SHADER_PROFILE_SHARP_BILINEAR_LITE,
    GX_SHADER_PROFILE_COUNT
};

class GxVideoOutput {
public:
    static constexpr unsigned MaxWidth = 640U;
    static constexpr unsigned MaxHeight = 480U;
    static constexpr unsigned BufferCount = 3U;

    GxVideoOutput();
    ~GxVideoOutput();

    bool init();
    void shutdown();

    /* Called synchronously from retro_video_refresh_t; never touches the GPU. */
    void submit_frame(const void *data, unsigned width, unsigned height,
                      std::size_t pitch, enum retro_pixel_format format);

    /* Uploads a pending CPU copy into a texture whose previous GPU fence is done. */
    bool upload_pending();

    /* Draw with the selected Point or Linear sampler, or queue a native Xenos shader quad. */
    void draw_game_image(float x, float y, float width, float height,
                         bool smoothing_enabled);

    /* Draw the queued native shader pass into the currently bound eDRAM target. */
    bool render_shader_pass(float framebuffer_width, float framebuffer_height);

    bool set_shader_profile(GxShaderProfile profile);
    GxShaderProfile shader_profile() const;
    bool shader_runtime_ready() const;

    /* Call after the frame's draw commands have been submitted. */
    void mark_current_texture_used();

    bool has_frame() const;
    unsigned frame_width() const;
    unsigned frame_height() const;

private:
    struct Slot {
        XsdkTexture texture;
        uint32_t fence;
        unsigned width;
        unsigned height;
        bool allocated;
        bool used;
    };

    static bool convert_row(uint32_t *destination,
                            const void *source,
                            unsigned width,
                            enum retro_pixel_format format);
    void initialize_shader_pipeline();
    void release_shader_pipeline();

    Slot slots_[BufferCount];
    uint32_t staging_[MaxWidth * MaxHeight];
    unsigned current_slot_;
    unsigned pending_width_;
    unsigned pending_height_;
    enum retro_pixel_format pending_format_;
    bool pending_;
    bool initialized_;

    XsdkShader vertex_shader_;
    XsdkShader pixel_shaders_[GX_SHADER_PROFILE_COUNT - 1U];
    bool vertex_shader_loaded_;
    bool pixel_shader_loaded_[GX_SHADER_PROFILE_COUNT - 1U];
    volatile uint32_t *quad_vertices_;
    XsdkSamplerState linear_sampler_;
    GxShaderProfile shader_profile_;
    bool shader_runtime_ready_;
    bool shader_draw_pending_;
    float shader_x_;
    float shader_y_;
    float shader_width_;
    float shader_height_;
};

#endif
