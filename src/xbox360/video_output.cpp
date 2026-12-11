#include "video_output.hpp"

#include <cstring>

#include "imgui.h"
#include "xsdk/gpu.h"

GxVideoOutput::GxVideoOutput()
    : current_slot_(BufferCount)
    , pending_width_(0U)
    , pending_height_(0U)
    , pending_format_(RETRO_PIXEL_FORMAT_0RGB1555)
    , pending_(false)
    , initialized_(false)
{
    std::memset(slots_, 0, sizeof(slots_));
    std::memset(staging_, 0, sizeof(staging_));
}

GxVideoOutput::~GxVideoOutput()
{
    shutdown();
}

bool GxVideoOutput::init()
{
    if (initialized_)
        return true;

    for (unsigned i = 0U; i < BufferCount; ++i) {
        const NTSTATUS status = xsdk_texture_create(
            &slots_[i].texture,
            XSDK_FORMAT_A8R8G8B8,
            MaxWidth,
            MaxHeight,
            1U,
            true);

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

    initialized_ = true;
    return true;
}

void GxVideoOutput::shutdown()
{
    for (unsigned i = 0U; i < BufferCount; ++i) {
        if (slots_[i].allocated) {
            xsdk_texture_free(&slots_[i].texture);
            slots_[i].allocated = false;
        }
    }

    current_slot_ = BufferCount;
    pending_ = false;
    initialized_ = false;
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
            /* Bit replication is exact for 5->8 bit expansion and avoids PPC divides. */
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
            /* Exact 5/6-bit expansion via bit replication, without slow divides. */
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

    /* Drop no game frame by blocking the core: keep the previous image if all textures are busy. */
    if (selected == BufferCount)
        return false;

    xsdk_texture_upload_rows(
        &slots_[selected].texture,
        0U,
        0U,
        pending_height_,
        staging_,
        MaxWidth * sizeof(uint32_t));

    slots_[selected].width = pending_width_;
    slots_[selected].height = pending_height_;
    slots_[selected].used = false;
    current_slot_ = selected;
    pending_ = false;
    return true;
}

void GxVideoOutput::draw_game_image(float x, float y, float width, float height,
                                    bool smoothing_enabled)
{
    if (!has_frame() || width <= 0.0f || height <= 0.0f)
        return;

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

void GxVideoOutput::mark_current_texture_used()
{
    if (!has_frame())
        return;

    Slot &slot = slots_[current_slot_];
    slot.fence = xsdk_gpu_fence();
    slot.used = true;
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
