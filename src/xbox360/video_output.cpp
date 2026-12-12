#include "video_output.hpp"

#include <cstring>

#include "genesis_plus_gx_xbox360_shaders.h"

#include "imgui.h"
#include "genesis_plus_gx_xbox360_shaders.h"
#include "xsdk/gpu.h"
#include "xsdk/shader.h"
#include "xsdk/shader.h"


void GxVideoOutput::initialize_shader_pipeline()
{
    static const XsdkVertexElement layout[] = {
        { .usage = XSDK_USAGE_POSITION, .format = XSDK_VERTEX_FLOAT2,
          .stream = 0U, .offset_bytes = 0U },
        { .usage = XSDK_USAGE_TEXCOORD, .usage_index = 0U,
          .format = XSDK_VERTEX_FLOAT2, .stream = 0U, .offset_bytes = 8U }
    };
    static const uint32_t stream_strides[] = { 16U };
    static const float quad[] = {
        -1.0f, -1.0f, 0.0f, 1.0f,
         1.0f, -1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 0.0f
    };
    static const XsdkBuiltShader *const built_pixel_shaders[] = {
        &smas_sharp_bilinear_xenos_frag,
        &smas_bilinear_xenos_frag,
        &smas_crt_xenos_frag,
        &smas_crt_aperture_xenos_frag,
        &smas_lcd_grid_xenos_frag
    };

    if (!NT_SUCCESS(xsdk_shader_load(&vertex_shader_, video_quad_vert.container,
                                     video_quad_vert.container_bytes)))
        return;
    vertex_shader_loaded_ = true;

    if (!NT_SUCCESS(xsdk_shader_set_vertex_layout(
            &vertex_shader_, layout,
            sizeof(layout) / sizeof(layout[0]), stream_strides)))
        return;

    for (unsigned i = 0U; i < GX_SHADER_PROFILE_COUNT - 1U; ++i) {
        if (NT_SUCCESS(xsdk_shader_load(
                &pixel_shaders_[i], built_pixel_shaders[i]->container,
                built_pixel_shaders[i]->container_bytes)))
            pixel_shader_loaded_[i] = true;
    }

    quad_vertices_ = xsdk_gpu_alloc(sizeof(quad));
    if (quad_vertices_ == nullptr)
        return;

    uint32_t words[sizeof(quad) / sizeof(uint32_t)];
    std::memcpy(words, quad, sizeof(quad));
    for (unsigned i = 0U; i < sizeof(words) / sizeof(words[0]); ++i)
        quad_vertices_[i] = words[i];
    xsdk_gpu_invalidate(xsdk_gpu_address(quad_vertices_), sizeof(quad));

    XsdkSampler sampler = {};
    sampler.mag_filter = XSDK_FILTER_LINEAR;
    sampler.min_filter = XSDK_FILTER_LINEAR;
    sampler.mip_filter = XSDK_FILTER_POINT;
    sampler.address_u = XSDK_ADDRESS_CLAMP;
    sampler.address_v = XSDK_ADDRESS_CLAMP;
    sampler.address_w = XSDK_ADDRESS_CLAMP;
    sampler.level_count = 1U;
    sampler.border = XSDK_BORDER_BLACK;
    xsdk_texture_sampler_state(&linear_sampler_, &sampler);

    for (unsigned i = 0U; i < GX_SHADER_PROFILE_COUNT - 1U; ++i)
        shader_runtime_ready_ = shader_runtime_ready_ || pixel_shader_loaded_[i];
    shader_runtime_ready_ = shader_runtime_ready_ && vertex_shader_loaded_;
}

void GxVideoOutput::release_shader_pipeline()
{
    shader_draw_pending_ = false;
    shader_runtime_ready_ = false;
    if (quad_vertices_ != nullptr) {
        xsdk_gpu_free(quad_vertices_);
        quad_vertices_ = nullptr;
    }
    for (unsigned i = 0U; i < GX_SHADER_PROFILE_COUNT - 1U; ++i) {
        if (pixel_shader_loaded_[i]) {
            xsdk_shader_free(&pixel_shaders_[i]);
            pixel_shader_loaded_[i] = false;
        }
    }
    if (vertex_shader_loaded_) {
        xsdk_shader_free(&vertex_shader_);
        vertex_shader_loaded_ = false;
    }
}

GxVideoOutput::GxVideoOutput()
    : current_slot_(BufferCount)
    , pending_width_(0U)
    , pending_height_(0U)
    , pending_format_(RETRO_PIXEL_FORMAT_0RGB1555)
    , pending_(false)
    , initialized_(false)
    , quad_vertices_(nullptr)
    , output_width_(0U)
    , output_height_(0U)
    , shader_fence_(0U)
    , processed_texture_allocated_(false)
    , vertex_shader_loaded_(false)
    , pixel_shader_loaded_(false)
    , shader_output_busy_(false)
    , shader_output_used_(false)
{
    std::memset(slots_, 0, sizeof(slots_));
    std::memset(staging_, 0, sizeof(staging_));
    std::memset(&processed_texture_, 0, sizeof(processed_texture_));
    std::memset(&vertex_shader_, 0, sizeof(vertex_shader_));
    std::memset(&sharp_bilinear_shader_, 0, sizeof(sharp_bilinear_shader_));
    std::memset(&sampler_state_, 0, sizeof(sampler_state_));
}

GxVideoOutput::~GxVideoOutput()
{
    shutdown();
}

bool GxVideoOutput::init(unsigned output_width, unsigned output_height)
{
    if (initialized_)
        return true;

    /* Xenos resolves use 32-pixel-wide bands; the display target must align. */
    if (output_width == 0U || output_height == 0U ||
        (output_width % 32U) != 0U)
        return false;

    output_width_ = output_width;
    output_height_ = output_height;

    for (unsigned i = 0U; i < BufferCount; ++i) {
        const NTSTATUS status = xsdk_texture_create(
            &slots_[i].texture, XSDK_FORMAT_A8R8G8B8,
            MaxWidth, MaxHeight, 1U, true);
        if (!NT_SUCCESS(status)) {
            shutdown();
            return false;
        }

        slots_[i].allocated = true;
        slots_[i].used = false;
        slots_[i].fence = 0U;
        slots_[i].width = 0U;
        slots_[i].height = 0U;
    }

    NTSTATUS status = xsdk_texture_create(
        &processed_texture_, XSDK_FORMAT_A8R8G8B8,
        output_width_, output_height_, 1U, true);
    if (!NT_SUCCESS(status)) {
        shutdown();
        return false;
    }
    processed_texture_allocated_ = true;

    status = xsdk_shader_load(
        &vertex_shader_, video_quad_vert.container,
        video_quad_vert.container_bytes);
    if (!NT_SUCCESS(status)) {
        shutdown();
        return false;
    }
    vertex_shader_loaded_ = true;

    status = xsdk_shader_load(
        &sharp_bilinear_shader_,
        smas_sharp_bilinear_xenos_frag.container,
        smas_sharp_bilinear_xenos_frag.container_bytes);
    if (!NT_SUCCESS(status)) {
        shutdown();
        return false;
    }
    pixel_shader_loaded_ = true;

    static const XsdkVertexElement layout[] = {
        { .usage = XSDK_USAGE_POSITION, .format = XSDK_VERTEX_FLOAT2,
          .offset_bytes = 0U },
        { .usage = XSDK_USAGE_TEXCOORD, .format = XSDK_VERTEX_FLOAT2,
          .offset_bytes = 8U }
    };
    status = xsdk_shader_set_vertex_layout(
        &vertex_shader_, layout, 2U, (const uint32_t[]){ 16U });
    if (!NT_SUCCESS(status)) {
        shutdown();
        return false;
    }

    quad_vertices_ = xsdk_gpu_alloc(64U);
    if (quad_vertices_ == nullptr) {
        shutdown();
        return false;
    }

    {
        const float quad[16] = {
            -1.0f, -1.0f, 0.0f, 1.0f,
             1.0f, -1.0f, 1.0f, 1.0f,
            -1.0f,  1.0f, 0.0f, 0.0f,
             1.0f,  1.0f, 1.0f, 0.0f
        };
        uint32_t words[16];
        std::memcpy(words, quad, sizeof(quad));
        for (unsigned i = 0U; i < 16U; ++i)
            quad_vertices_[i] = words[i];
        xsdk_gpu_invalidate(xsdk_gpu_address(quad_vertices_), sizeof(quad));
    }

    const XsdkSampler sampler = {
        .mag_filter = XSDK_FILTER_LINEAR,
        .min_filter = XSDK_FILTER_LINEAR,
        .mip_filter = XSDK_FILTER_POINT,
        .address_u = XSDK_ADDRESS_CLAMP,
        .address_v = XSDK_ADDRESS_CLAMP
    };
    xsdk_texture_sampler_state(&sampler_state_, &sampler);

    initialize_shader_pipeline();
    initialized_ = true;
    return true;
}

void GxVideoOutput::shutdown()
{
    release_shader_pipeline();
    if (shader_output_busy_ && !xsdk_gpu_fence_done(shader_fence_))
        (void)xsdk_gpu_wait(shader_fence_, 1000U);

    if (processed_texture_allocated_) {
        xsdk_texture_free(&processed_texture_);
        processed_texture_allocated_ = false;
    }
    if (pixel_shader_loaded_) {
        xsdk_shader_free(&sharp_bilinear_shader_);
        pixel_shader_loaded_ = false;
    }
    if (vertex_shader_loaded_) {
        xsdk_shader_free(&vertex_shader_);
        vertex_shader_loaded_ = false;
    }
    if (quad_vertices_ != nullptr) {
        xsdk_gpu_free(quad_vertices_);
        quad_vertices_ = nullptr;
    }

    for (unsigned i = 0U; i < BufferCount; ++i) {
        if (slots_[i].allocated) {
            xsdk_texture_free(&slots_[i].texture);
            slots_[i].allocated = false;
        }
    }

    current_slot_ = BufferCount;
    pending_ = false;
    initialized_ = false;
    output_width_ = 0U;
    output_height_ = 0U;
    shader_output_busy_ = false;
    shader_output_used_ = false;
}

bool GxVideoOutput::convert_row(uint32_t *destination,
                                const void *source,
                                unsigned width,
                                enum retro_pixel_format format)
{
    if (destination == nullptr || source == nullptr || width == 0U)
        return false;

    if (format == RETRO_PIXEL_FORMAT_0RGB1555) {
        const uint16_t *pixels = static_cast<const uint16_t *>(source);
        for (unsigned x = 0U; x < width; ++x) {
            const uint16_t value = pixels[x];
            const uint32_t red5 = (value >> 10U) & 0x1FU;
            const uint32_t green5 = (value >> 5U) & 0x1FU;
            const uint32_t blue5 = value & 0x1FU;
            const uint32_t red = (red5 << 3U) | (red5 >> 2U);
            const uint32_t green = (green5 << 3U) | (green5 >> 2U);
            const uint32_t blue = (blue5 << 3U) | (blue5 >> 2U);
            destination[x] = 0xFF000000U | (red << 16U) |
                             (green << 8U) | blue;
        }
        return true;
    }

    if (format == RETRO_PIXEL_FORMAT_RGB565) {
        const uint16_t *pixels = static_cast<const uint16_t *>(source);
        for (unsigned x = 0U; x < width; ++x) {
            const uint16_t value = pixels[x];
            const uint32_t red5 = (value >> 11U) & 0x1FU;
            const uint32_t green6 = (value >> 5U) & 0x3FU;
            const uint32_t blue5 = value & 0x1FU;
            const uint32_t red = (red5 << 3U) | (red5 >> 2U);
            const uint32_t green = (green6 << 2U) | (green6 >> 4U);
            const uint32_t blue = (blue5 << 3U) | (blue5 >> 2U);
            destination[x] = 0xFF000000U | (red << 16U) |
                             (green << 8U) | blue;
        }
        return true;
    }

    if (format == RETRO_PIXEL_FORMAT_XRGB8888) {
        const uint32_t *pixels = static_cast<const uint32_t *>(source);
        for (unsigned x = 0U; x < width; ++x)
            destination[x] = 0xFF000000U | (pixels[x] & 0x00FFFFFFU);
        return true;
    }

    return false;
}

void GxVideoOutput::submit_frame(const void *data,
                                 unsigned width,
                                 unsigned height,
                                 std::size_t pitch,
                                 enum retro_pixel_format format)
{
    if (!initialized_ || data == nullptr ||
        width == 0U || height == 0U ||
        width > MaxWidth || height > MaxHeight)
        return;

    const unsigned bytes_per_pixel =
        format == RETRO_PIXEL_FORMAT_XRGB8888 ? 4U : 2U;
    if (pitch < static_cast<std::size_t>(width) * bytes_per_pixel)
        return;

    const uint8_t *source = static_cast<const uint8_t *>(data);
    for (unsigned y = 0U; y < height; ++y) {
        const void *row = source + static_cast<std::size_t>(y) * pitch;
        if (!convert_row(&staging_[y * MaxWidth], row, width, format))
            return;
    }

    pending_width_ = width;
    pending_height_ = height;
    pending_format_ = format;
    pending_ = true;
}

bool GxVideoOutput::upload_pending()
{
    if (!initialized_ || !pending_)
        return false;

    unsigned selected = BufferCount;
    for (unsigned i = 0U; i < BufferCount; ++i) {
        if (!slots_[i].allocated)
            continue;
        if (!slots_[i].used || xsdk_gpu_fence_done(slots_[i].fence)) {
            selected = i;
            break;
        }
    }

    if (selected == BufferCount)
        return false;

    xsdk_texture_upload_rows(
        &slots_[selected].texture, 0U, 0U, pending_height_,
        staging_, MaxWidth * sizeof(uint32_t));
    xsdk_gpu_invalidate(
        slots_[selected].texture.address, slots_[selected].texture.size_bytes);

    slots_[selected].width = pending_width_;
    slots_[selected].height = pending_height_;
    slots_[selected].used = false;
    current_slot_ = selected;
    pending_ = false;
    return true;
}

bool GxVideoOutput::render_sharp_bilinear(
    const Slot &slot, float x, float y, float width, float height)
{
    if (!vertex_shader_loaded_ || !pixel_shader_loaded_ ||
        !processed_texture_allocated_ || quad_vertices_ == nullptr)
        return false;

    if (shader_output_busy_) {
        if (!xsdk_gpu_fence_done(shader_fence_))
            return false;
        shader_output_busy_ = false;
    }

    const float source_width = static_cast<float>(slot.width);
    const float source_height = static_cast<float>(slot.height);
    const float params[28] = {
        0.0f, 0.0f, 1.0f, 1.0f,
        source_width, source_height,
        1.0f / static_cast<float>(MaxWidth),
        1.0f / static_cast<float>(MaxHeight),
        width, height, 1.0f / width, 1.0f / height,
        0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
        0.0f, 0.0f, source_width, source_height,
        1.0f, 0.0f, 0.0f, 0.0f
    };

    xsdk_gpu_set_target(output_width_, output_height_);
    xsdk_gpu_set_viewport(x, y, width, height, 0.0f, 1.0f);
    xsdk_gpu_set_scissor(
        static_cast<uint32_t>(x), static_cast<uint32_t>(y),
        static_cast<uint32_t>(width), static_cast<uint32_t>(height));
    xsdk_gpu_set_shaders(&vertex_shader_, &sharp_bilinear_shader_);
    xsdk_built_shader_set_literals(&video_quad_vert);
    xsdk_built_shader_set_literals(&smas_sharp_bilinear_xenos_frag);
    xsdk_gpu_set_pixel_constants(
        SMAS_SHARP_BILINEAR_XENOS_PUSH, params,
        SMAS_SHARP_BILINEAR_XENOS_PUSH_REGISTERS);
    xsdk_gpu_set_texture(
        SMAS_SHARP_BILINEAR_XENOS_SAMPLER_0_0,
        &slot.texture, &sampler_state_);
    xsdk_gpu_set_vertices(0U, xsdk_gpu_address(quad_vertices_), 64U);
    xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_STRIP, 4U);
    xsdk_gpu_resolve_texture(&processed_texture_, 0xFF000000U);
    shader_output_used_ = true;
    return true;
}

void GxVideoOutput::draw_game_image(float x, float y, float width, float height,
                                    bool smoothing_enabled)
{
    shader_draw_pending_ = false;
    if (!has_frame() || width <= 0.0f || height <= 0.0f)
        return;

    if (shader_profile_ != GX_SHADER_PROFILE_PIXEL_PERFECT &&
        shader_runtime_ready_ &&
        pixel_shader_loaded_[static_cast<unsigned>(shader_profile_) - 1U]) {
        shader_x_ = x;
        shader_y_ = y;
        shader_width_ = width;
        shader_height_ = height;
        shader_draw_pending_ = true;
        return;
    }

    const Slot &slot = slots_[current_slot_];
    const ImVec2 size(width, height);
    const ImVec2 uv0(0.0f, 0.0f);
    const ImVec2 uv1(
        static_cast<float>(slot.width) / static_cast<float>(MaxWidth),
        static_cast<float>(slot.height) / static_cast<float>(MaxHeight));

    ImDrawList *draw_list = ImGui::GetWindowDrawList();
    const ImDrawCallback nearest =
        ImGui::GetPlatformIO().DrawCallback_SetSamplerNearest;
    const ImDrawCallback linear =
        ImGui::GetPlatformIO().DrawCallback_SetSamplerLinear;

    const ImDrawCallback selected_sampler =
        smoothing_enabled ? linear : nearest;
    if (selected_sampler != nullptr)
        draw_list->AddCallback(selected_sampler, nullptr);

    ImGui::SetCursorScreenPos(ImVec2(x, y));
    ImGui::Image(
        static_cast<ImTextureID>(reinterpret_cast<intptr_t>(
            const_cast<XsdkTexture *>(&slot.texture))),
        size,
        uv0,
        uv1);

    if (linear != nullptr)
        draw_list->AddCallback(linear, nullptr);
}

bool GxVideoOutput::render_shader_pass(float framebuffer_width,
                                       float framebuffer_height)
{
    if (!shader_draw_pending_)
        return false;

    shader_draw_pending_ = false;
    if (!shader_runtime_ready_ ||
        shader_profile_ == GX_SHADER_PROFILE_PIXEL_PERFECT ||
        !has_frame() ||
        shader_width_ <= 0.0f || shader_height_ <= 0.0f)
        return false;

    const unsigned shader_index =
        static_cast<unsigned>(shader_profile_) - 1U;
    if (shader_index >= GX_SHADER_PROFILE_COUNT - 1U ||
        !pixel_shader_loaded_[shader_index])
        return false;

    const Slot &slot = slots_[current_slot_];

    /* The SMAS/Xenos filters use a linear source sampler and a single eDRAM pass. */
    XsdkRaster raster_setting = {};
    XsdkRasterState raster_state = {};
    raster_setting.cull = XSDK_CULL_NONE;
    raster_setting.fill = XSDK_FILL_SOLID;
    xsdk_gpu_raster_state(&raster_state, &raster_setting);
    xsdk_gpu_set_raster(&raster_state);

    xsdk_gpu_set_viewport(shader_x_, shader_y_, shader_width_,
                          shader_height_, 0.0f, 1.0f);
    xsdk_gpu_set_shaders(&vertex_shader_, &pixel_shaders_[shader_index]);
    xsdk_built_shader_set_literals(&video_quad_vert);

    static const XsdkBuiltShader *const built_pixel_shaders[] = {
        &smas_sharp_bilinear_xenos_frag,
        &smas_bilinear_xenos_frag,
        &smas_crt_xenos_frag,
        &smas_crt_aperture_xenos_frag,
        &smas_lcd_grid_xenos_frag
    };
    static const uint32_t sampler_slots[] = {
        SMAS_SHARP_BILINEAR_XENOS_FRAG_SAMPLER_0_0,
        SMAS_BILINEAR_XENOS_FRAG_SAMPLER_0_0,
        SMAS_CRT_XENOS_FRAG_SAMPLER_0_0,
        SMAS_CRT_APERTURE_XENOS_FRAG_SAMPLER_0_0,
        SMAS_LCD_GRID_XENOS_FRAG_SAMPLER_0_0
    };
    static const uint32_t push_registers[] = {
        SMAS_SHARP_BILINEAR_XENOS_FRAG_PUSH,
        SMAS_BILINEAR_XENOS_FRAG_PUSH,
        SMAS_CRT_XENOS_FRAG_PUSH,
        SMAS_CRT_APERTURE_XENOS_FRAG_PUSH,
        SMAS_LCD_GRID_XENOS_FRAG_PUSH
    };
    static const uint32_t push_register_counts[] = {
        SMAS_SHARP_BILINEAR_XENOS_FRAG_PUSH_REGISTERS,
        SMAS_BILINEAR_XENOS_FRAG_PUSH_REGISTERS,
        SMAS_CRT_XENOS_FRAG_PUSH_REGISTERS,
        SMAS_CRT_APERTURE_XENOS_FRAG_PUSH_REGISTERS,
        SMAS_LCD_GRID_XENOS_FRAG_PUSH_REGISTERS
    };

    xsdk_built_shader_set_literals(built_pixel_shaders[shader_index]);
    xsdk_gpu_set_texture(sampler_slots[shader_index], &slot.texture,
                         &linear_sampler_);

    const float source_width = static_cast<float>(slot.width);
    const float source_height = static_cast<float>(slot.height);
    const float output_width = shader_width_;
    const float output_height = shader_height_;
    const float scanline_strength =
        shader_profile_ == GX_SHADER_PROFILE_CRT ? 0.58f :
        shader_profile_ == GX_SHADER_PROFILE_CRT_APERTURE ? 0.68f :
        shader_profile_ == GX_SHADER_PROFILE_LCD_GRID ? 0.52f : 0.0f;

    /* Seven vec4s match the shared SMAS Xenos Push block; unused fields stay neutral. */
    const float push[28] = {
        shader_x_, shader_y_, output_width, output_height,
        source_width, source_height,
        1.0f / static_cast<float>(MaxWidth),
        1.0f / static_cast<float>(MaxHeight),
        output_width, output_height,
        1.0f / output_width, 1.0f / output_height,
        0.0f, scanline_strength, 0.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
        0.0f, 0.0f, source_width, source_height,
        1.0f, 0.0f, 0.0f, 0.0f
    };
    xsdk_gpu_set_pixel_constants(push_registers[shader_index], push,
                                 push_register_counts[shader_index]);
    xsdk_gpu_set_vertices(0U, xsdk_gpu_address(quad_vertices_),
                          4U * 4U * sizeof(uint32_t));
    xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_STRIP, 4U);

    /* Restore the full target viewport before ImGui draws the menu and overlays. */
    xsdk_gpu_set_viewport(0.0f, 0.0f, framebuffer_width,
                          framebuffer_height, 0.0f, 1.0f);
    return true;
}

bool GxVideoOutput::set_shader_profile(GxShaderProfile profile)
{
    const unsigned value = static_cast<unsigned>(profile);
    if (value >= GX_SHADER_PROFILE_COUNT)
        return false;
    if (profile != GX_SHADER_PROFILE_PIXEL_PERFECT &&
        (!shader_runtime_ready_ || !pixel_shader_loaded_[value - 1U]))
        return false;
    shader_profile_ = profile;
    return true;
}

GxShaderProfile GxVideoOutput::shader_profile() const
{
    return shader_profile_;
}

bool GxVideoOutput::shader_runtime_ready() const
{
    return shader_runtime_ready_;
}

void GxVideoOutput::mark_current_texture_used()
{
    if (!has_frame())
        return;

    Slot &slot = slots_[current_slot_];
    slot.fence = xsdk_gpu_fence();
    slot.used = true;
    if (shader_output_used_) {
        shader_fence_ = slot.fence;
        shader_output_busy_ = true;
        shader_output_used_ = false;
    }
}

bool GxVideoOutput::has_frame() const
{
    return initialized_ && current_slot_ < BufferCount &&
           slots_[current_slot_].allocated &&
           slots_[current_slot_].width > 0U &&
           slots_[current_slot_].height > 0U;
}

unsigned GxVideoOutput::frame_width() const
{
    return has_frame() ? slots_[current_slot_].width : 0U;
}

unsigned GxVideoOutput::frame_height() const
{
    return has_frame() ? slots_[current_slot_].height : 0U;
}
