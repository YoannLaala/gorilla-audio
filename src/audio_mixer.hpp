#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>

namespace Gorilla::Audio
{
    class AudioMixer
    {
    public:
        explicit AudioMixer(bool open_device = true, uint32_t sample_rate = 48000);
        ~AudioMixer();
        AudioMixer(const AudioMixer&) = delete;
        AudioMixer& operator=(const AudioMixer&) = delete;

        void play(const std::filesystem::path& file, float gain = 1);
        void start_stream(uint32_t capacity_frames, float gain = 1);
        void stop_stream();
        uint32_t submit(std::span<const float> stereo_pcm);
        uint64_t stream_frames_played() const;
        void render(std::span<float> stereo_pcm);

    private:
        struct State;
        std::unique_ptr<State> m_state;
    };
}
