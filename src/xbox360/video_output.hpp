#ifndef GX_XBOX360_VIDEO_OUTPUT_HPP
#define GX_XBOX360_VIDEO_OUTPUT_HPP

#include <cstddef>
#include <cstdint>

#include <libretro.h>
#include <xsdk/texture.h>
#include <xsdk/shader.h>

#include "video_settings.h"

struct ImVec2;

class GxVideoOutput {
public:
    static constexpr unsigned MaxWidth = 640U;
    static constexpr unsigned MaxHeight = 480U;
    static constexpr unsigned BufferCount = 3U;

    GxVideoOutput();
    ~GxVideoOutput();

    bool init(unsigned output_width, unsigned output_height);
    void shutdown();

    /* Called synchronously from retro_video_refresh_t; never touches the GPU. */
    void submit_frame(const void *data, unsigned width, unsigned height,
                      std::size_t pitch, enum retro_pixel_format format);

    /* Uploads a pending CPU copy into a texture whose previous GPU fence is done. */
    bool upload_pending();

    /* Apply the Xenos Sharp Bilinear pass when smoothing is enabled. */
    void draw_game_image(float x, float y, float width, float height,
                         bool smoothing_enabled);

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

    bool render_sharp_bilinear(const Slot &slot, float x, float y,
                               float width, float height);

    Slot slots_[BufferCount];
    uint32_t staging_[MaxWidth * MaxHeight];
    unsigned current_slot_;
    unsigned pending_width_;
    unsigned pending_height_;
    enum retro_pixel_format pending_format_;
    bool pending_;
    bool initialized_;

    XsdkTexture processed_texture_;
    XsdkShader vertex_shader_;
    XsdkShader sharp_bilinear_shader_;
    XsdkSamplerState sampler_state_;
    volatile uint32_t *quad_vertices_;
    uint32_t output_width_;
    uint32_t output_height_;
    uint32_t shader_fence_;
    bool processed_texture_allocated_;
    bool vertex_shader_loaded_;
    bool pixel_shader_loaded_;
    bool shader_output_busy_;
    bool shader_output_used_;
};

#endif
