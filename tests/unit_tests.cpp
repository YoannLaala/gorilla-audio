#include "audio_mixer.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <string_view>

int main(int argc, char** argv)
{
    if (argc != 2 || std::string_view(argv[1]) != "pcm-mix")
        return 1;

    try
    {
        Gorilla::Audio::AudioMixer mixer(false);
        mixer.start_stream(1024, 0.5f);
        std::array<float, 2048> input;
        input.fill(0.6f);
        if (mixer.submit(input) != 1024 || mixer.submit(input) != 0)
            return 1;

        std::array<float, 1024> output{};
        mixer.render(output);
        if (std::abs(output[64] - 0.3f) > 0.015f || mixer.stream_frames_played() < 512)
            return 1;

        if (mixer.submit(input) != 512)
            return 1;
        mixer.stop_stream();
        mixer.render(output);
        return std::abs(output[64]) < 0.001f ? 0 : 1;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
