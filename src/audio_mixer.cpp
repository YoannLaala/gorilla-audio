#include "audio_mixer.hpp"

#include <miniaudio.h>

#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>

namespace Gorilla::Audio
{
    namespace
    {
        void require(ma_result result)
        {
            if (result != MA_SUCCESS)
                throw std::runtime_error(ma_result_description(result));
        }

        struct Voice
        {
            ma_sound sound{};
            bool initialized = false;

            ~Voice()
            {
                if (initialized)
                    ma_sound_uninit(&sound);
            }
        };

        struct Stream
        {
            ma_pcm_rb ring{};
            uint64_t written = 0;
            bool initialized = false;
            std::unique_ptr<Voice> voice;

            ~Stream()
            {
                voice.reset();
                if (initialized)
                    ma_pcm_rb_uninit(&ring);
            }
        };
    }

    struct AudioMixer::State
    {
        ma_engine engine{};
        bool initialized = false;
        bool device = false;
        std::unique_ptr<Stream> stream;
        std::vector<std::unique_ptr<Voice>> voices;

        ~State()
        {
            stream.reset();
            voices.clear();
            if (initialized)
                ma_engine_uninit(&engine);
        }
    };

    AudioMixer::AudioMixer(bool open_device, uint32_t sample_rate)
        : m_state(std::make_unique<State>())
    {
        if (sample_rate == 0)
            throw std::invalid_argument("Expected a nonzero audio sample rate");

        auto config = ma_engine_config_init();
        config.channels = 2;
        config.sampleRate = sample_rate;
        config.noDevice = !open_device;
        require(ma_engine_init(&config, &m_state->engine));
        m_state->initialized = true;
        m_state->device = open_device;
    }

    AudioMixer::~AudioMixer() = default;

    void AudioMixer::play(const std::filesystem::path& file, float gain)
    {
        std::erase_if(m_state->voices, [](const auto& voice) { return ma_sound_at_end(&voice->sound); });
        auto voice = std::make_unique<Voice>();
#if defined(_WIN32)
        require(ma_sound_init_from_file_w(&m_state->engine, file.c_str(), 0, nullptr, nullptr, &voice->sound));
#else
        require(ma_sound_init_from_file(&m_state->engine, file.c_str(), 0, nullptr, nullptr, &voice->sound));
#endif
        voice->initialized = true;
        ma_sound_set_volume(&voice->sound, gain);
        require(ma_sound_start(&voice->sound));
        m_state->voices.push_back(std::move(voice));
    }

    void AudioMixer::start_stream(uint32_t capacity_frames, float gain)
    {
        if (capacity_frames == 0)
            throw std::invalid_argument("Expected a nonzero PCM queue capacity");
        auto stream = std::make_unique<Stream>();
        require(ma_pcm_rb_init(ma_format_f32, 2, capacity_frames, nullptr, nullptr, &stream->ring));
        stream->initialized = true;
        ma_pcm_rb_set_sample_rate(&stream->ring, ma_engine_get_sample_rate(&m_state->engine));

        stream->voice = std::make_unique<Voice>();
        auto& voice = *stream->voice;
        require(ma_sound_init_from_data_source(&m_state->engine, &stream->ring, MA_SOUND_FLAG_NO_SPATIALIZATION,
            nullptr, &voice.sound));
        voice.initialized = true;
        ma_sound_set_volume(&voice.sound, gain);
        require(ma_sound_start(&voice.sound));
        m_state->stream = std::move(stream);
    }

    void AudioMixer::stop_stream()
    {
        m_state->stream.reset();
    }

    uint32_t AudioMixer::submit(std::span<const float> pcm)
    {
        if (!m_state->stream || pcm.size() % 2 != 0 || pcm.size() / 2 > std::numeric_limits<uint32_t>::max())
            return 0;

        auto& ring = m_state->stream->ring;
        uint32_t written = 0;
        const uint32_t frames = static_cast<uint32_t>(pcm.size() / 2);
        while (written < frames)
        {
            ma_uint32 count = frames - written;
            void* output = nullptr;
            require(ma_pcm_rb_acquire_write(&ring, &count, &output));
            if (count == 0)
                break;

            std::memcpy(output, pcm.data() + size_t(written) * 2, size_t(count) * 2 * sizeof(float));
            require(ma_pcm_rb_commit_write(&ring, count));
            written += count;
        }
        m_state->stream->written += written;
        return written;
    }

    uint64_t AudioMixer::stream_frames_played() const
    {
        if (!m_state->stream)
            return 0;
        return m_state->stream->written - ma_pcm_rb_available_read(&m_state->stream->ring);
    }

    void AudioMixer::render(std::span<float> pcm)
    {
        if (m_state->device || pcm.size() % 2 != 0)
            throw std::invalid_argument("Manual mixing requires a device-free stereo mixer");
        require(ma_engine_read_pcm_frames(&m_state->engine, pcm.data(), pcm.size() / 2, nullptr));
    }
}
