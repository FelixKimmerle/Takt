#pragma once

#include "score.hpp"

#include <array>
#include <cstddef>
#include <mutex>
#include <vector>

namespace takt
{

// Data-driven instrument voice model (additive harmonics + ADSR + harmonic damping).
// To add a new instrument preset:
//   1. Add an enum entry to InstrumentPreset in score.hpp (and string mapping in score.cpp).
//   2. Return its InstrumentProfile from instrument_profile() in synth.cpp.
// For sample-based or physical-modeling instruments later, replace or extend the
// voice evaluation loop in Synthesizer::render_stereo().
struct InstrumentProfile
{
    const char* name = "Piano";
    float attack_s = 0.008f;
    float decay_s = 0.45f;
    float sustain_level = 0.25f;
    float release_s = 0.18f;
    float harmonic_decay = 2.2f; // higher harmonics decay faster for acoustic warmth
    float vibrato_rate_hz = 0.0f;
    float vibrato_depth = 0.0f;
    std::array<float, 6> harmonics{1.0f, 0.42f, 0.20f, 0.10f, 0.05f, 0.02f};
};

InstrumentProfile instrument_profile(InstrumentPreset preset);

struct ScheduledNote
{
    double start_sec = 0.0;
    double end_sec = 0.0;
    double start_beat = 0.0;
    double end_beat = 0.0;
    double freq_hz = 440.0;
    float velocity = 0.7f;
    InstrumentPreset instrument = InstrumentPreset::Piano;
};

struct TempoPoint
{
    double beat = 0.0;
    double sec = 0.0;
    int bpm = 120;
};

struct PlaybackTimeline
{
    std::vector<ScheduledNote> notes;
    std::vector<TempoPoint> tempo_map;
    double total_beats = 0.0;
    double total_sec = 0.0;

    double beat_to_sec(double beat) const;
    double sec_to_beat(double sec) const;
};

PlaybackTimeline build_playback_timeline(const Score& score);

class Synthesizer
{
  public:
    Synthesizer();

    void load_score(const Score& score);
    void play(double start_beat = -1.0);
    void pause();
    void stop();
    void seek_beat(double beat);

    void trigger_preview_note(const Pitch& pitch, InstrumentPreset preset = InstrumentPreset::Piano,
                              float duration_s = 0.35f, float velocity = 0.65f);

    void set_master_volume(float vol);
    float master_volume() const;

    bool is_playing() const;
    double current_beat() const;
    double total_beats() const;

    // Render interleaved stereo float PCM frames (safe to call from audio callback thread)
    void render_stereo(float* out_interleaved, size_t num_frames, int sample_rate);

  private:
    struct Voice
    {
        double freq_hz = 440.0;
        double phase = 0.0;
        double age_s = 0.0;
        double gate_s = 0.5;
        float velocity = 0.7f;
        InstrumentProfile profile;
        bool active = true;
    };

    mutable std::mutex mutex_;
    PlaybackTimeline timeline_;
    std::vector<Voice> voices_;
    size_t next_note_idx_ = 0;
    double play_sec_ = 0.0;
    bool playing_ = false;
    float master_volume_ = 0.75f;
};

} // namespace takt
