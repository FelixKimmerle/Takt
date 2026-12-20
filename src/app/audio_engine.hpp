#pragma once

#include "synth.hpp"

#include <SDL3/SDL.h>

namespace takt::ui
{

class AudioEngine
{
  public:
    AudioEngine() = default;
    ~AudioEngine();
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool init(Synthesizer* synth);
    void shutdown();

    bool is_ready() const
    {
        return stream_ != nullptr;
    }

  private:
    static void SDLCALL audio_callback(void* userdata, SDL_AudioStream* stream, int additional_amount,
                                       int total_amount);

    SDL_AudioStream* stream_ = nullptr;
    Synthesizer* synth_ = nullptr;
    int sample_rate_ = 48000;
};

} // namespace takt::ui
