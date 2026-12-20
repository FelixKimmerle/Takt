#include "synth.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace takt
{
namespace
{

constexpr double kTwoPi = 6.28318530717958647692;

float dynamic_velocity(Dynamic d, float current)
{
    switch (d)
    {
    case Dynamic::PP:
        return 0.28f;
    case Dynamic::P:
        return 0.42f;
    case Dynamic::MP:
        return 0.56f;
    case Dynamic::MF:
        return 0.70f;
    case Dynamic::F:
        return 0.85f;
    case Dynamic::FF:
        return 0.98f;
    case Dynamic::None:
        return current;
    }
    return current;
}

} // namespace

InstrumentProfile instrument_profile(InstrumentPreset preset)
{
    switch (preset)
    {
    case InstrumentPreset::Piano:
        return InstrumentProfile{
            "Piano", 0.006f, 0.55f, 0.18f, 0.22f, 2.4f, 0.0f, 0.0f, {1.00f, 0.45f, 0.22f, 0.11f, 0.05f, 0.02f}};
    case InstrumentPreset::ElectricPiano:
        return InstrumentProfile{"Electric Piano",
                                 0.008f,
                                 0.75f,
                                 0.28f,
                                 0.30f,
                                 1.8f,
                                 4.5f,
                                 0.002f,
                                 {1.00f, 0.28f, 0.08f, 0.05f, 0.02f, 0.01f}};
    case InstrumentPreset::Organ:
        return InstrumentProfile{
            "Organ", 0.015f, 0.05f, 0.85f, 0.08f, 0.0f, 0.0f, 0.0f, {1.00f, 0.65f, 0.45f, 0.30f, 0.18f, 0.10f}};
    case InstrumentPreset::Plucked:
        return InstrumentProfile{
            "Plucked", 0.003f, 0.35f, 0.02f, 0.15f, 3.6f, 0.0f, 0.0f, {1.00f, 0.55f, 0.35f, 0.22f, 0.12f, 0.06f}};
    case InstrumentPreset::Harpsichord:
        return InstrumentProfile{
            "Harpsichord", 0.002f, 0.40f, 0.12f, 0.09f, 1.5f, 0.0f, 0.0f, {0.85f, 0.72f, 0.58f, 0.42f, 0.28f, 0.18f}};
    case InstrumentPreset::SoftSine:
        return InstrumentProfile{
            "Soft Sine", 0.015f, 0.25f, 0.65f, 0.15f, 0.4f, 0.0f, 0.0f, {1.00f, 0.06f, 0.0f, 0.0f, 0.0f, 0.0f}};
    }
    return InstrumentProfile{};
}

double PlaybackTimeline::beat_to_sec(double beat) const
{
    if (tempo_map.empty())
    {
        return beat * 0.5;
    }
    const TempoPoint* pt = &tempo_map.front();
    for (const auto& tp : tempo_map)
    {
        if (tp.beat <= beat + 1e-9)
        {
            pt = &tp;
        }
        else
        {
            break;
        }
    }
    return pt->sec + (beat - pt->beat) * (60.0 / static_cast<double>(std::max(20, pt->bpm)));
}

double PlaybackTimeline::sec_to_beat(double sec) const
{
    if (tempo_map.empty())
    {
        return sec * 2.0;
    }
    const TempoPoint* pt = &tempo_map.front();
    for (const auto& tp : tempo_map)
    {
        if (tp.sec <= sec + 1e-9)
        {
            pt = &tp;
        }
        else
        {
            break;
        }
    }
    return pt->beat + (sec - pt->sec) * (static_cast<double>(std::max(20, pt->bpm)) / 60.0);
}

PlaybackTimeline build_playback_timeline(const Score& raw_score)
{
    Score score = raw_score;
    score.ensure_non_empty();

    PlaybackTimeline tl;
    const size_t num_staves = score.staves.size();
    const size_t num_measures = static_cast<size_t>(score.measure_count());

    // Build global measure beat & tempo map
    std::vector<double> m_beat_start(num_measures, 0.0);
    std::vector<double> m_beat_dur(num_measures, 4.0);
    double cur_beat = 0.0;
    double cur_sec = 0.0;
    int cur_bpm = std::clamp(score.tempo_bpm, 20, 360);
    tl.tempo_map.push_back(TempoPoint{0.0, 0.0, cur_bpm});

    for (size_t mi = 0; mi < num_measures; ++mi)
    {
        if (score.staves[0].measures.size() > mi && score.staves[0].measures[mi].tempo_change.has_value())
        {
            const int nbpm = std::clamp(*score.staves[0].measures[mi].tempo_change, 20, 360);
            if (nbpm != cur_bpm)
            {
                cur_bpm = nbpm;
                tl.tempo_map.push_back(TempoPoint{cur_beat, cur_sec, cur_bpm});
            }
        }
        m_beat_start[mi] = cur_beat;
        double max_b = 0.0;
        for (size_t si = 0; si < num_staves; ++si)
        {
            const TimeSignature ts = score.effective_time(si, mi);
            double sb = 0.0;
            if (mi < score.staves[si].measures.size())
            {
                for (const auto& ev : score.staves[si].measures[mi].events)
                {
                    sb += ev.is_whole_measure_rest ? ts.measure_quarter_beats().to_double()
                                                   : ev.effective_quarter_beats().to_double();
                }
            }
            if (sb <= 1e-4)
            {
                sb = ts.measure_quarter_beats().to_double();
            }
            max_b = std::max(max_b, sb);
        }
        m_beat_dur[mi] = max_b;
        cur_beat += max_b;
        cur_sec += max_b * (60.0 / static_cast<double>(cur_bpm));
    }
    tl.total_beats = cur_beat;
    tl.total_sec = cur_sec;

    // Schedule notes per staff, merging tied notes cleanly
    for (size_t si = 0; si < num_staves; ++si)
    {
        const auto& st = score.staves[si];
        float cur_vel = 0.68f;
        // Map midi -> index in tl.notes for currently tied notes
        std::map<int, size_t> active_ties;

        for (size_t mi = 0; mi < st.measures.size() && mi < num_measures; ++mi)
        {
            const TimeSignature ts = score.effective_time(si, mi);
            double local_beat = 0.0;
            for (const auto& ev : st.measures[mi].events)
            {
                const double dur_b = ev.is_whole_measure_rest ? ts.measure_quarter_beats().to_double()
                                                              : ev.effective_quarter_beats().to_double();
                const double b0 = m_beat_start[mi] + local_beat;
                const double b1 = b0 + dur_b;
                local_beat += dur_b;

                cur_vel = dynamic_velocity(ev.dynamic, cur_vel);

                if (ev.is_rest)
                {
                    active_ties.clear();
                    continue;
                }

                const double t0 = tl.beat_to_sec(b0);
                double t1 = tl.beat_to_sec(b1);
                if (ev.articulations & ArticFermata)
                {
                    t1 = t0 + (t1 - t0) * 1.55;
                }
                else if (ev.articulations & ArticStaccato)
                {
                    t1 = t0 + (t1 - t0) * 0.52;
                }
                else if (ev.articulations & ArticTenuto)
                {
                    t1 = t0 + (t1 - t0) * 0.98;
                }
                else
                {
                    t1 = t0 + (t1 - t0) * 0.92;
                }

                float vel = cur_vel;
                if (ev.articulations & ArticAccent)
                {
                    vel = std::min(1.0f, vel * 1.22f);
                }

                std::map<int, size_t> next_ties;
                for (const auto& n : ev.notes)
                {
                    const int midi = n.pitch.midi_note();
                    auto it = active_ties.find(midi);
                    if (n.tie_end && it != active_ties.end())
                    {
                        auto& existing = tl.notes[it->second];
                        existing.end_sec = std::max(existing.end_sec, t1);
                        existing.end_beat = std::max(existing.end_beat, b1);
                        if (n.tie_start)
                        {
                            next_ties[midi] = it->second;
                        }
                    }
                    else
                    {
                        ScheduledNote sn;
                        sn.start_sec = t0;
                        sn.end_sec = std::max(t0 + 0.04, t1);
                        sn.start_beat = b0;
                        sn.end_beat = b1;
                        sn.freq_hz = n.pitch.frequency_hz();
                        sn.velocity = vel;
                        sn.instrument = st.instrument;
                        const size_t idx = tl.notes.size();
                        tl.notes.push_back(sn);
                        if (n.tie_start)
                        {
                            next_ties[midi] = idx;
                        }
                    }
                }
                active_ties = std::move(next_ties);
            }
        }
    }

    std::sort(tl.notes.begin(), tl.notes.end(),
              [](const ScheduledNote& a, const ScheduledNote& b)
              {
                  return a.start_sec < b.start_sec;
              });

    return tl;
}

Synthesizer::Synthesizer() = default;

void Synthesizer::load_score(const Score& score)
{
    std::lock_guard<std::mutex> lk(mutex_);
    const double prev_beat = timeline_.sec_to_beat(play_sec_);
    timeline_ = build_playback_timeline(score);
    if (playing_)
    {
        play_sec_ = std::min(timeline_.beat_to_sec(prev_beat), timeline_.total_sec);
        next_note_idx_ = 0;
        while (next_note_idx_ < timeline_.notes.size() && timeline_.notes[next_note_idx_].start_sec < play_sec_)
        {
            ++next_note_idx_;
        }
    }
    else
    {
        play_sec_ = std::min(play_sec_, timeline_.total_sec);
    }
}

void Synthesizer::play(double start_beat)
{
    std::lock_guard<std::mutex> lk(mutex_);
    if (start_beat >= 0.0)
    {
        play_sec_ = timeline_.beat_to_sec(std::clamp(start_beat, 0.0, timeline_.total_beats));
    }
    else if (play_sec_ >= timeline_.total_sec - 0.01)
    {
        play_sec_ = 0.0;
    }
    voices_.clear();
    next_note_idx_ = 0;
    while (next_note_idx_ < timeline_.notes.size() && timeline_.notes[next_note_idx_].start_sec < play_sec_ - 1e-4)
    {
        ++next_note_idx_;
    }
    playing_ = true;
}

void Synthesizer::pause()
{
    std::lock_guard<std::mutex> lk(mutex_);
    playing_ = false;
    for (auto& v : voices_)
    {
        v.gate_s = std::min(v.gate_s, v.age_s);
    }
}

void Synthesizer::stop()
{
    std::lock_guard<std::mutex> lk(mutex_);
    playing_ = false;
    play_sec_ = 0.0;
    next_note_idx_ = 0;
    voices_.clear();
}

void Synthesizer::seek_beat(double beat)
{
    std::lock_guard<std::mutex> lk(mutex_);
    play_sec_ = timeline_.beat_to_sec(std::clamp(beat, 0.0, timeline_.total_beats));
    next_note_idx_ = 0;
    while (next_note_idx_ < timeline_.notes.size() && timeline_.notes[next_note_idx_].start_sec < play_sec_ - 1e-4)
    {
        ++next_note_idx_;
    }
    voices_.clear();
}

void Synthesizer::trigger_preview_note(const Pitch& pitch, InstrumentPreset preset, float duration_s, float velocity)
{
    std::lock_guard<std::mutex> lk(mutex_);
    if (voices_.size() > 48)
    {
        voices_.erase(voices_.begin());
    }
    Voice v;
    v.freq_hz = pitch.frequency_hz();
    v.gate_s = std::max(0.05, static_cast<double>(duration_s));
    v.velocity = std::clamp(velocity, 0.05f, 1.0f);
    v.profile = instrument_profile(preset);
    v.active = true;
    voices_.push_back(v);
}

void Synthesizer::set_master_volume(float vol)
{
    std::lock_guard<std::mutex> lk(mutex_);
    master_volume_ = std::clamp(vol, 0.0f, 1.5f);
}

float Synthesizer::master_volume() const
{
    std::lock_guard<std::mutex> lk(mutex_);
    return master_volume_;
}

bool Synthesizer::is_playing() const
{
    std::lock_guard<std::mutex> lk(mutex_);
    return playing_;
}

double Synthesizer::current_beat() const
{
    std::lock_guard<std::mutex> lk(mutex_);
    return timeline_.sec_to_beat(play_sec_);
}

double Synthesizer::total_beats() const
{
    std::lock_guard<std::mutex> lk(mutex_);
    return timeline_.total_beats;
}

void Synthesizer::render_stereo(float* out_interleaved, size_t num_frames, int sample_rate)
{
    std::lock_guard<std::mutex> lk(mutex_);
    const double dt = 1.0 / static_cast<double>(std::max(8000, sample_rate));

    for (size_t i = 0; i < num_frames; ++i)
    {
        if (playing_)
        {
            while (next_note_idx_ < timeline_.notes.size() && timeline_.notes[next_note_idx_].start_sec <= play_sec_)
            {
                const auto& sn = timeline_.notes[next_note_idx_++];
                if (voices_.size() < 64)
                {
                    Voice v;
                    v.freq_hz = sn.freq_hz;
                    v.gate_s = std::max(0.04, sn.end_sec - sn.start_sec);
                    v.velocity = sn.velocity;
                    v.profile = instrument_profile(sn.instrument);
                    v.active = true;
                    voices_.push_back(v);
                }
            }
            play_sec_ += dt;
            if (play_sec_ > timeline_.total_sec + 0.45 && voices_.empty())
            {
                playing_ = false;
                play_sec_ = 0.0;
                next_note_idx_ = 0;
            }
        }

        double mix = 0.0;
        for (auto& v : voices_)
        {
            if (!v.active)
            {
                continue;
            }

            const double t = v.age_s;
            const auto& p = v.profile;

            // Compute ADSR amplitude envelope
            double env = 0.0;
            if (t < v.gate_s)
            {
                if (t < p.attack_s)
                {
                    env = t / std::max(1e-4, static_cast<double>(p.attack_s));
                }
                else
                {
                    const double dt_dec = t - p.attack_s;
                    const double dec_factor = std::exp(-dt_dec / std::max(0.02, static_cast<double>(p.decay_s)));
                    env = p.sustain_level + (1.0 - p.sustain_level) * dec_factor;
                }
            }
            else
            {
                const double rel_t = t - v.gate_s;
                if (rel_t >= p.release_s)
                {
                    v.active = false;
                    continue;
                }
                const double gate_dec =
                    std::exp(-std::max(0.0, v.gate_s - p.attack_s) / std::max(0.02, static_cast<double>(p.decay_s)));
                const double gate_env = p.sustain_level + (1.0 - p.sustain_level) * gate_dec;
                env = gate_env * (1.0 - rel_t / std::max(1e-4, static_cast<double>(p.release_s)));
            }

            double freq = v.freq_hz;
            if (p.vibrato_rate_hz > 0.0f && p.vibrato_depth > 0.0f)
            {
                freq *= 1.0 + static_cast<double>(p.vibrato_depth) *
                                  std::sin(kTwoPi * static_cast<double>(p.vibrato_rate_hz) * t);
            }

            v.phase += kTwoPi * freq * dt;
            if (v.phase > kTwoPi)
            {
                v.phase -= kTwoPi;
            }

            double sample = 0.0;
            for (size_t h = 0; h < p.harmonics.size(); ++h)
            {
                const float amp = p.harmonics[h];
                if (amp <= 0.0001f)
                {
                    continue;
                }
                const double h_num = static_cast<double>(h + 1);
                if (freq * h_num >= 0.45 * static_cast<double>(sample_rate))
                {
                    break;
                }
                const double h_damp =
                    (h == 0 || p.harmonic_decay <= 0.0f)
                        ? 1.0
                        : std::exp(-static_cast<double>(p.harmonic_decay) * static_cast<double>(h) * t);
                sample += static_cast<double>(amp) * h_damp * std::sin(v.phase * h_num);
            }

            mix += sample * env * static_cast<double>(v.velocity) * 0.22;
            v.age_s += dt;
        }

        // Remove finished voices periodically
        if (i == num_frames - 1)
        {
            voices_.erase(std::remove_if(voices_.begin(), voices_.end(),
                                         [](const Voice& v)
                                         {
                                             return !v.active;
                                         }),
                          voices_.end());
        }

        // Gentle soft limiter
        const float out = static_cast<float>(std::tanh(mix * static_cast<double>(master_volume_)));
        out_interleaved[i * 2 + 0] = out;
        out_interleaved[i * 2 + 1] = out;
    }
}

} // namespace takt
