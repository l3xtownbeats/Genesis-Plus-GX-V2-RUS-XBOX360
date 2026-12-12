#include "audio_output.hpp"

#include <cstring>

#include <xsdk/audio.h>
#include <xsdk/thread.h>

GxAudioOutput::GxAudioOutput()
    : write_index_(0U)
    , read_index_(0U)
    , underruns_(0U)
    , overruns_(0U)
    , thread_(0U)
    , resample_phase_(0.0)
    , resample_step_(1.0)
    , last_sample_rate_(48000.0)
    , previous_left_(0)
    , previous_right_(0)
    , have_previous_(false)
    , running_(false)
    , audio_open_(false)
    , initialized_(false)
{
    std::memset(ring_, 0, sizeof(ring_));
}

GxAudioOutput::~GxAudioOutput()
{
    shutdown();
}

bool GxAudioOutput::init()
{
    if (initialized_)
        return true;

    write_index_ = 0U;
    read_index_ = 0U;
    underruns_ = 0U;
    overruns_ = 0U;
    resample_phase_ = 0.0;
    resample_step_ = 1.0;
    last_sample_rate_ = 48000.0;
    have_previous_ = false;

    /* XSDK's eight-frame queue is its documented safe starting point (~43 ms). */
    if (!NT_SUCCESS(xsdk_audio_open(XSDK_AUDIO_FRAMES_AHEAD_DEFAULT)))
        return false;

    audio_open_ = true;
    __atomic_store_n(&running_, 1U, __ATOMIC_RELEASE);

    const NTSTATUS status = xsdk_thread_create(
        &thread_,
        64U * 1024U,
        &GxAudioOutput::feeder_entry,
        this);
    if (!NT_SUCCESS(status)) {
        __atomic_store_n(&running_, 0U, __ATOMIC_RELEASE);
        xsdk_audio_close();
        audio_open_ = false;
        thread_ = 0U;
        return false;
    }

    initialized_ = true;
    return true;
}

void GxAudioOutput::shutdown()
{
    if (!initialized_ && !audio_open_)
        return;

    __atomic_store_n(&running_, 0U, __ATOMIC_RELEASE);
    if (audio_open_) {
        xsdk_audio_close();
        audio_open_ = false;
    }

    if (thread_ != 0U) {
        /*
         * Closing the audio device wakes a feeder blocked in
         * xsdk_audio_next_frame(). Wait for actual thread termination before
         * releasing its handle; a bounded poll followed by NtClose could
         * leave the feeder accessing this object after shutdown returned.
         */
        (void)NtWaitForSingleObjectEx(thread_, USER_MODE, 0U, nullptr);
        NtClose(thread_);
        thread_ = 0U;
    }

    initialized_ = false;
}

bool GxAudioOutput::push_output_frame(int16_t left, int16_t right)
{
    const uint32_t write = __atomic_load_n(&write_index_, __ATOMIC_RELAXED);
    const uint32_t read = __atomic_load_n(&read_index_, __ATOMIC_ACQUIRE);

    if (write - read >= RingSize) {
        __atomic_add_fetch(&overruns_, 1U, __ATOMIC_RELAXED);
        return false;
    }

    ring_[write & RingMask].left = left;
    ring_[write & RingMask].right = right;
    __atomic_store_n(&write_index_, write + 1U, __ATOMIC_RELEASE);
    return true;
}

bool GxAudioOutput::pop_output_frame(StereoFrame *frame)
{
    if (frame == nullptr)
        return false;

    const uint32_t read = __atomic_load_n(&read_index_, __ATOMIC_RELAXED);
    const uint32_t write = __atomic_load_n(&write_index_, __ATOMIC_ACQUIRE);

    if (read == write)
        return false;

    *frame = ring_[read & RingMask];
    __atomic_store_n(&read_index_, read + 1U, __ATOMIC_RELEASE);
    return true;
}

std::size_t GxAudioOutput::submit(const int16_t *interleaved,
                                 std::size_t input_frames,
                                 double input_sample_rate)
{
    if (!initialized_ || interleaved == nullptr || input_sample_rate < 8000.0 ||
        input_sample_rate > 192000.0)
        return 0U;

    if (input_sample_rate != last_sample_rate_) {
        last_sample_rate_ = input_sample_rate;
        resample_step_ = 48000.0 / input_sample_rate;
        if (resample_phase_ >= 1.0)
            resample_phase_ = 0.0;
    }

    for (std::size_t i = 0U; i < input_frames; ++i) {
        const int16_t left = interleaved[i * 2U];
        const int16_t right = interleaved[i * 2U + 1U];

        if (!have_previous_) {
            previous_left_ = left;
            previous_right_ = right;
            have_previous_ = true;
            (void)push_output_frame(left, right);
            continue;
        }

        resample_phase_ += resample_step_;
        while (resample_phase_ >= 1.0) {
            const double fraction =
                1.0 - ((resample_phase_ - 1.0) / resample_step_);
            const double left_value =
                static_cast<double>(previous_left_) +
                (static_cast<double>(left) - previous_left_) * fraction;
            const double right_value =
                static_cast<double>(previous_right_) +
                (static_cast<double>(right) - previous_right_) * fraction;

            (void)push_output_frame(
                static_cast<int16_t>(left_value),
                static_cast<int16_t>(right_value));
            resample_phase_ -= 1.0;
        }

        previous_left_ = left;
        previous_right_ = right;
    }

    return input_frames;
}

uint32_t GxAudioOutput::underruns() const
{
    return __atomic_load_n(&underruns_, __ATOMIC_RELAXED);
}

uint32_t GxAudioOutput::overruns() const
{
    return __atomic_load_n(&overruns_, __ATOMIC_RELAXED);
}

uint32_t GxAudioOutput::feeder_entry(void *context)
{
    if (context == nullptr)
        return 1U;
    return static_cast<GxAudioOutput *>(context)->feeder_loop();
}

uint32_t GxAudioOutput::feeder_loop()
{
    while (__atomic_load_n(&running_, __ATOMIC_ACQUIRE) != 0U) {
        float *output = nullptr;
        const NTSTATUS status = xsdk_audio_next_frame(50U, &output);

        if (__atomic_load_n(&running_, __ATOMIC_ACQUIRE) == 0U)
            break;
        if (status == STATUS_IO_TIMEOUT)
            continue;
        if (status == STATUS_INVALID_HANDLE)
            break;
        if (!NT_SUCCESS(status) || output == nullptr)
            continue;

        float *const left = output;
        float *const right = output + XSDK_AUDIO_FRAME_SAMPLES;
        float *const centre = output + 2U * XSDK_AUDIO_FRAME_SAMPLES;
        float *const lfe = output + 3U * XSDK_AUDIO_FRAME_SAMPLES;
        float *const back_left = output + 4U * XSDK_AUDIO_FRAME_SAMPLES;
        float *const back_right = output + 5U * XSDK_AUDIO_FRAME_SAMPLES;

        bool had_audio = false;
        for (uint32_t i = 0U; i < XSDK_AUDIO_FRAME_SAMPLES; ++i) {
            StereoFrame sample = {};
            if (pop_output_frame(&sample)) {
                left[i] = static_cast<float>(sample.left) / 32768.0f;
                right[i] = static_cast<float>(sample.right) / 32768.0f;
                had_audio = true;
            } else {
                left[i] = 0.0f;
                right[i] = 0.0f;
                __atomic_add_fetch(&underruns_, 1U, __ATOMIC_RELAXED);
            }
            centre[i] = 0.0f;
            lfe[i] = 0.0f;
            back_left[i] = 0.0f;
            back_right[i] = 0.0f;
        }

        (void)had_audio;
        xsdk_audio_queue_frame();
    }

    return 0U;
}
