#ifndef GX_XBOX360_AUDIO_OUTPUT_HPP
#define GX_XBOX360_AUDIO_OUTPUT_HPP

#include <cstddef>
#include <cstdint>

#include <xsdk/kernel.h>

class GxAudioOutput {
public:
    GxAudioOutput();
    ~GxAudioOutput();

    bool init();
    void shutdown();

    /* Called from retro_audio_sample_batch: no locks, allocation or waits. */
    std::size_t submit(const int16_t *interleaved,
                       std::size_t input_frames,
                       double input_sample_rate);

    uint32_t underruns() const;
    uint32_t overruns() const;

private:
    struct StereoFrame {
        int16_t left;
        int16_t right;
    };

    static constexpr uint32_t RingSize = 32768U;
    static constexpr uint32_t RingMask = RingSize - 1U;

    static uint32_t feeder_entry(void *context);
    uint32_t feeder_loop();

    bool push_output_frame(int16_t left, int16_t right);
    bool pop_output_frame(StereoFrame *frame);

    StereoFrame ring_[RingSize];
    volatile uint32_t write_index_;
    volatile uint32_t read_index_;
    volatile uint32_t underruns_;
    volatile uint32_t overruns_;

    HANDLE thread_;
    double resample_phase_;
    double resample_step_;
    double last_sample_rate_;
    int16_t previous_left_;
    int16_t previous_right_;
    bool have_previous_;
    volatile uint32_t running_;
    bool audio_open_;
    bool initialized_;
};

#endif
