#include "takt_format.hpp"

#include "takt_source_parts.hpp"

#include <algorithm>
#include <sstream>

namespace takt
{
namespace
{

constexpr char kStepChars[7] = {'C', 'D', 'E', 'F', 'G', 'A', 'B'};

std::string format_pitch_for_key(const Pitch& p, const KeySignature& key)
{
    std::string out;
    out.push_back(kStepChars[static_cast<int>(p.step)]);
    const int def_alt = key.default_alter(p.step);
    if (p.alter != def_alt || p.force_accidental)
    {
        if (p.alter == 2)
        {
            out += "##";
        }
        else if (p.alter == 1)
        {
            out += "#";
        }
        else if (p.alter == -1)
        {
            out += "b";
        }
        else if (p.alter == -2)
        {
            out += "bb";
        }
        else
        {
            out += "=";
        }
    }
    out += std::to_string(p.octave);
    return out;
}

std::string format_duration(const Duration& d)
{
    std::string out = "/" + std::to_string(static_cast<int>(d.base));
    for (int i = 0; i < d.dots; ++i)
    {
        out.push_back('.');
    }
    return out;
}

std::string format_articulations(uint8_t a)
{
    std::string out;
    if (a & ArticStaccato)
    {
        out.push_back('!');
    }
    if (a & ArticAccent)
    {
        out.push_back('^');
    }
    if (a & ArticTenuto)
    {
        out.push_back('_');
    }
    if (a & ArticFermata)
    {
        out.push_back('@');
    }
    return out;
}

std::string escape_lyric(const std::string& text)
{
    std::string out;
    out.reserve(text.size());
    for (char c : text)
    {
        if (c == '"' || c == '\\')
        {
            out.push_back('\\');
        }
        out.push_back(c);
    }
    return out;
}

} // namespace

namespace detail
{

std::string header_line(const std::string& key, const std::string& value)
{
    return value.empty() ? key + ":" : key + ": " + value;
}

std::vector<std::pair<std::string, std::string>> header_entries(const Score& score)
{
    std::vector<std::pair<std::string, std::string>> out;
    out.emplace_back("title", score.title);
    if (!score.subtitle.empty())
    {
        out.emplace_back("subtitle", score.subtitle);
    }
    if (!score.composer.empty())
    {
        out.emplace_back("composer", score.composer);
    }
    out.emplace_back("tempo", std::to_string(score.tempo_bpm));
    out.emplace_back("time", score.time_sig.to_string());
    out.emplace_back("key", score.key_sig.to_string());
    out.emplace_back("clef", clef_to_string(score.default_clef));
    if (score.default_instrument != InstrumentPreset::Piano)
    {
        out.emplace_back("instrument", instrument_to_string(score.default_instrument));
    }
    return out;
}

bool staff_needs_declaration(const Score& score, size_t si)
{
    const auto& st = score.staves[si];
    return score.staves.size() > 1 || !st.name.empty() || st.clef != score.default_clef ||
           st.instrument != score.default_instrument;
}

std::string staff_declaration(const Score& score, size_t si)
{
    const auto& st = score.staves[si];
    std::string out = "staff: " + (st.name.empty() ? ("Staff " + std::to_string(si + 1)) : st.name) +
                      " (clef: " + clef_to_string(st.clef);
    if (st.instrument != score.default_instrument)
    {
        out += std::string(", instrument: ") + instrument_to_string(st.instrument);
    }
    return out + ")";
}

std::string measure_text(const Score& score, size_t si, size_t mi, bool at_line_start)
{
    std::ostringstream out;
    const auto& m = score.staves[si].measures[mi];
    const KeySignature cur_key = score.effective_key(si, mi);
    // ":|:" closes the previous measure and opens this one with a repeat start; mid-line that start
    // is already written as part of the previous measure's ":|:".
    const bool start_implied_by_previous = !at_line_start && mi > 0 && m.start_barline == Barline::RepeatStart &&
                                           score.staves[si].measures[mi - 1].end_barline == Barline::RepeatBoth;
    if (at_line_start || (m.start_barline != Barline::Normal && !start_implied_by_previous))
    {
        out << barline_to_takt(m.start_barline);
    }

    if (m.clef_change)
    {
        out << " @clef(" << clef_to_string(*m.clef_change) << ")";
    }
    if (m.key_change)
    {
        out << " @key(" << m.key_change->to_string() << ")";
    }
    if (m.time_change)
    {
        out << " @time(" << m.time_change->to_string() << ")";
    }
    if (m.tempo_change)
    {
        out << " @tempo(" << *m.tempo_change << ")";
    }

    int open_tuplet = 0;
    for (const auto& ev : m.events)
    {
        if (open_tuplet != 0 && (!ev.tuplet.active() || ev.tuplet.group_id != open_tuplet))
        {
            out << "}";
            open_tuplet = 0;
        }

        out << " ";
        if (ev.tuplet.active() && ev.tuplet.group_id != open_tuplet)
        {
            out << ev.tuplet.actual;
            if (!(ev.tuplet.actual == 3 && ev.tuplet.normal == 2))
            {
                out << ":" << ev.tuplet.normal;
            }
            out << "{";
            open_tuplet = ev.tuplet.group_id;
        }

        if (ev.dynamic != Dynamic::None)
        {
            out << "\\" << dynamic_to_string(ev.dynamic) << " ";
        }
        if (ev.slur_start)
        {
            out << "(";
        }

        if (ev.is_rest)
        {
            out << (ev.is_whole_measure_rest ? std::string("R") : ("r" + format_duration(ev.duration)));
        }
        else if (ev.notes.size() == 1)
        {
            const auto& n = ev.notes[0];
            out << format_pitch_for_key(n.pitch, cur_key) << format_duration(ev.duration);
            if (n.tie_start)
            {
                out << "~";
            }
        }
        else if (ev.notes.size() > 1)
        {
            const bool all_tied = std::all_of(ev.notes.begin(), ev.notes.end(),
                                              [](const Note& n)
                                              {
                                                  return n.tie_start;
                                              });
            out << "[";
            for (size_t ni = 0; ni < ev.notes.size(); ++ni)
            {
                if (ni > 0)
                {
                    out << " ";
                }
                out << format_pitch_for_key(ev.notes[ni].pitch, cur_key);
                if (!all_tied && ev.notes[ni].tie_start)
                {
                    out << "~";
                }
            }
            out << "]" << format_duration(ev.duration);
            if (all_tied)
            {
                out << "~";
            }
        }

        out << format_articulations(ev.articulations);
        if (!ev.lyric.empty())
        {
            out << " \"" << escape_lyric(ev.lyric) << "\"";
        }
        if (ev.slur_end)
        {
            out << ")";
        }
    }

    if (open_tuplet != 0)
    {
        out << "}";
    }
    out << " " << barline_to_takt(m.end_barline);
    std::string text = out.str();
    return (!text.empty() && text.front() == ' ') ? text.substr(1) : text;
}

} // namespace detail

std::string serialize_takt(const Score& score)
{
    std::ostringstream out;
    for (const auto& [key, value] : detail::header_entries(score))
    {
        out << detail::header_line(key, value) << "\n";
    }

    constexpr size_t kMeasuresPerLine = 2;
    for (size_t si = 0; si < score.staves.size(); ++si)
    {
        const auto& st = score.staves[si];
        out << "\n";
        if (detail::staff_needs_declaration(score, si))
        {
            out << detail::staff_declaration(score, si) << "\n";
        }
        for (size_t mi = 0; mi < st.measures.size(); ++mi)
        {
            const bool line_start = mi % kMeasuresPerLine == 0;
            out << (line_start ? "" : " ") << detail::measure_text(score, si, mi, line_start);
            if ((mi + 1) % kMeasuresPerLine == 0 || mi + 1 == st.measures.size())
            {
                out << "\n";
            }
        }
    }
    return out.str();
}

} // namespace takt
