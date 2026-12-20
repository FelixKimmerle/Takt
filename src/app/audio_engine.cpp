#include "audio_engine.hpp"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace takt::ui
{

AudioEngine::~AudioEngine()
{
    shutdown();
}

void SDLCALL AudioEngine::audio_callback(void* userdata, SDL_AudioStream* stream, int additional_amount,
                                         int /*total_amount*/)
{
    auto* self = static_cast<AudioEngine*>(userdata);
    if (!self || !self->synth_ || additional_amount <= 0)
    {
        return;
    }
    const size_t frames = static_cast<size_t>(additional_amount) / (sizeof(float) * 2u);
    if (frames == 0)
    {
        return;
    }
    constexpr size_t kChunk = 512;
    float buf[kChunk * 2];
    size_t remaining = frames;
    while (remaining > 0)
    {
        const size_t n = std::min(remaining, kChunk);
        self->synth_->render_stereo(buf, n, self->sample_rate_);
        SDL_PutAudioStreamData(stream, buf, static_cast<int>(n * 2u * sizeof(float)));
        remaining -= n;
    }
}

bool AudioEngine::init(Synthesizer* synth)
{
    shutdown();
    synth_ = synth;

    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        std::fprintf(stderr, "Takt audio: SDL audio unavailable (%s)\n", SDL_GetError());
        return false;
    }

    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = sample_rate_;

    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &AudioEngine::audio_callback, this);
    if (!stream_)
    {
        std::fprintf(stderr, "Takt audio: failed to open playback stream (%s)\n", SDL_GetError());
        return false;
    }

    SDL_ResumeAudioStreamDevice(stream_);
    return true;
}

void AudioEngine::shutdown()
{
    if (stream_)
    {
        SDL_DestroyAudioStream(stream_);
        stream_ = nullptr;
    }
    synth_ = nullptr;
}

} // namespace takt::ui
