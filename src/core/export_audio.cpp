#include "export.hpp"
#include "synth.hpp"

#include <shine.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <vector>

namespace takt
{
namespace
{

struct ShineGuard
{
    shine_t handle = nullptr;
    ~ShineGuard()
    {
        if (handle)
        {
            shine_close(handle);
        }
    }
};

} // namespace

std::vector<uint8_t> export_mp3_bytes(const Score& score, int bitrate_kbps, int sample_rate, std::string* err)
{
    if (shine_check_config(sample_rate, bitrate_kbps) < 0)
    {
        if (err)
        {
            *err = "unsupported MP3 sample rate (" + std::to_string(sample_rate) + " Hz) or bitrate (" +
                   std::to_string(bitrate_kbps) + " kbps); try 44100/48000 Hz and 128/192/256/320 kbps";
        }
        return {};
    }

    shine_config_t cfg{};
    shine_set_config_mpeg_defaults(&cfg.mpeg);
    cfg.wave.channels = 2;
    cfg.wave.samplerate = sample_rate;
    cfg.mpeg.mode = SHINE_JOINT_STEREO;
    cfg.mpeg.bitrate = bitrate_kbps;
    cfg.mpeg.quality = SHINE_QUALITY_MAX;

    ShineGuard enc{shine_initialise(&cfg)};
    if (!enc.handle)
    {
        if (err)
        {
            *err = "failed to initialize shine MP3 encoder";
        }
        return {};
    }

    const int pass_samples = shine_samples_per_pass(enc.handle);
    if (pass_samples <= 0)
    {
        if (err)
        {
            *err = "invalid encoder frame size";
        }
        return {};
    }

    const PlaybackTimeline tl = build_playback_timeline(score);
    const double min_duration_s = std::max(0.5, tl.total_sec + 0.65);
    const double max_duration_s = std::max(min_duration_s + 1.0, tl.total_sec + 3.0);
    const size_t min_frames = static_cast<size_t>(std::ceil(min_duration_s * static_cast<double>(sample_rate)));
    const size_t max_frames = static_cast<size_t>(std::ceil(max_duration_s * static_cast<double>(sample_rate)));

    Synthesizer synth;
    synth.load_score(score);
    synth.set_master_volume(0.85f);
    synth.play(0.0);

    std::vector<uint8_t> mp3;
    const size_t approx_bytes =
        static_cast<size_t>(max_duration_s * (static_cast<double>(bitrate_kbps) * 1000.0 / 8.0)) + 8192;
    mp3.reserve(approx_bytes);

    int info_len = 0;
    unsigned char* info_ptr = shine_info_frame(enc.handle, nullptr, 0, &info_len);
    if (info_ptr && info_len > 0)
    {
        mp3.insert(mp3.end(), info_ptr, info_ptr + info_len);
    }

    std::vector<float> fbuf(static_cast<size_t>(pass_samples) * 2, 0.0f);
    std::vector<int16_t> ibuf(static_cast<size_t>(pass_samples) * 2, 0);

    size_t rendered_frames = 0;
    while (rendered_frames < max_frames && (synth.is_playing() || rendered_frames < min_frames))
    {
        synth.render_stereo(fbuf.data(), static_cast<size_t>(pass_samples), sample_rate);
        for (size_t i = 0; i < fbuf.size(); ++i)
        {
            const float clamped = std::clamp(fbuf[i], -1.0f, 1.0f);
            ibuf[i] = static_cast<int16_t>(std::lround(clamped * 32767.0f));
        }

        int written = 0;
        unsigned char* data = shine_encode_buffer_interleaved(enc.handle, ibuf.data(), &written);
        if (written < 0)
        {
            if (err)
            {
                *err = "MP3 encoder failed while encoding audio buffer";
            }
            return {};
        }
        if (data && written > 0)
        {
            mp3.insert(mp3.end(), data, data + written);
        }
        rendered_frames += static_cast<size_t>(pass_samples);
    }

    int flush_written = 0;
    unsigned char* flush_data = shine_flush(enc.handle, &flush_written);
    if (flush_written < 0)
    {
        if (err)
        {
            *err = "MP3 encoder failed while flushing stream";
        }
        return {};
    }
    if (flush_data && flush_written > 0)
    {
        mp3.insert(mp3.end(), flush_data, flush_data + flush_written);
    }

    if (info_len > 0)
    {
        int final_info_len = 0;
        unsigned char* final_info =
            shine_info_frame(enc.handle, nullptr, static_cast<long>(rendered_frames), &final_info_len);
        if (final_info && final_info_len == info_len && mp3.size() >= static_cast<size_t>(final_info_len))
        {
            std::memcpy(mp3.data(), final_info, static_cast<size_t>(final_info_len));
        }
    }

    return mp3;
}

bool export_mp3(const std::string& path, const Score& score, int bitrate_kbps, int sample_rate, std::string* err)
{
    const std::vector<uint8_t> bytes = export_mp3_bytes(score, bitrate_kbps, sample_rate, err);
    if (bytes.empty())
    {
        if (err && err->empty())
        {
            *err = "MP3 encoder produced empty output";
        }
        return false;
    }

    std::ofstream out(path, std::ios::binary);
    if (!out)
    {
        if (err)
        {
            *err = "cannot open output file: " + path;
        }
        return false;
    }
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!out)
    {
        if (err)
        {
            *err = "failed writing MP3 file: " + path;
        }
        return false;
    }
    return true;
}

} // namespace takt
