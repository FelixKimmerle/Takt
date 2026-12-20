#include "score.hpp"
#include "text_util.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <tuple>

namespace takt
{
namespace
{

constexpr int kStepSemitones[7] = {0, 2, 4, 5, 7, 9, 11};
constexpr char kStepChars[7] = {'C', 'D', 'E', 'F', 'G', 'A', 'B'};

// Circle-of-fifths ordering of key-signature accidentals.
constexpr Step kSharpOrder[7] = {Step::F, Step::C, Step::G, Step::D, Step::A, Step::E, Step::B};
constexpr Step kFlatOrder[7] = {Step::B, Step::E, Step::A, Step::D, Step::G, Step::C, Step::F};

} // namespace

int Pitch::midi_note() const
{
    const int base = (octave + 1) * 12 + kStepSemitones[static_cast<int>(step)];
    return std::clamp(base + alter, 0, 127);
}

double Pitch::frequency_hz() const
{
    return 440.0 * std::pow(2.0, (static_cast<double>(midi_note()) - 69.0) / 12.0);
}

std::string Pitch::to_string() const
{
    std::string out;
    out.push_back(kStepChars[static_cast<int>(step)]);
    if (alter == 2)
    {
        out += "##";
    }
    else if (alter == 1)
    {
        out += "#";
    }
    else if (alter == -1)
    {
        out += "b";
    }
    else if (alter == -2)
    {
        out += "bb";
    }
    else if (force_accidental)
    {
        out += "=";
    }
    out += std::to_string(octave);
    return out;
}

Rational Duration::whole_notes() const
{
    Rational r(1, static_cast<int>(base));
    if (dots == 1)
    {
        r = r * Rational(3, 2);
    }
    else if (dots >= 2)
    {
        r = r * Rational(7, 4);
    }
    return r;
}

Rational Duration::quarter_beats() const
{
    return whole_notes() * Rational(4, 1);
}

int Duration::beam_level() const
{
    switch (base)
    {
    case DurationBase::Eighth:
        return 1;
    case DurationBase::Sixteenth:
        return 2;
    case DurationBase::ThirtySecond:
        return 3;
    default:
        return 0;
    }
}

int KeySignature::default_alter(Step s) const
{
    if (fifths > 0)
    {
        const int n = std::min(fifths, 7);
        for (int i = 0; i < n; ++i)
        {
            if (kSharpOrder[i] == s)
            {
                return 1;
            }
        }
    }
    else if (fifths < 0)
    {
        const int n = std::min(-fifths, 7);
        for (int i = 0; i < n; ++i)
        {
            if (kFlatOrder[i] == s)
            {
                return -1;
            }
        }
    }
    return 0;
}

std::string KeySignature::to_string() const
{
    static const char* const kMajorNames[15] = {
        "Cb", "Gb", "Db", "Ab", "Eb", "Bb", "F", "C", "G", "D", "A", "E", "B", "F#", "C#",
    };
    static const char* const kMinorNames[15] = {
        "Abm", "Ebm", "Bbm", "Fm", "Cm", "Gm", "Dm", "Am", "Em", "Bm", "F#m", "C#m", "G#m", "D#m", "A#m",
    };
    const int idx = std::clamp(fifths + 7, 0, 14);
    return minor ? kMinorNames[idx] : kMajorNames[idx];
}

std::optional<KeySignature> KeySignature::parse(const std::string& str)
{
    const std::string low = detail::to_lower(detail::trim(str));
    if (low.empty())
    {
        return std::nullopt;
    }
    struct Entry
    {
        const char* name;
        int fifths;
        bool minor;
    };
    static constexpr Entry kTable[] = {
        {"cb", -7, false}, {"gb", -6, false}, {"db", -5, false}, {"ab", -4, false}, {"eb", -3, false},
        {"bb", -2, false}, {"f", -1, false},  {"c", 0, false},   {"g", 1, false},   {"d", 2, false},
        {"a", 3, false},   {"e", 4, false},   {"b", 5, false},   {"f#", 6, false},  {"c#", 7, false},
        {"abm", -7, true}, {"ebm", -6, true}, {"bbm", -5, true}, {"fm", -4, true},  {"cm", -3, true},
        {"gm", -2, true},  {"dm", -1, true},  {"am", 0, true},   {"em", 1, true},   {"bm", 2, true},
        {"f#m", 3, true},  {"c#m", 4, true},  {"g#m", 5, true},  {"d#m", 6, true},  {"a#m", 7, true},
        {"h", 5, false},   {"hm", 2, true}, // German notation convenience
    };
    for (const auto& e : kTable)
    {
        if (low == e.name)
        {
            return KeySignature{e.fifths, e.minor};
        }
    }
    return std::nullopt;
}

std::string TimeSignature::to_string() const
{
    return std::to_string(num) + "/" + std::to_string(den);
}

std::optional<TimeSignature> TimeSignature::parse(const std::string& text)
{
    const std::string str = detail::trim(text);
    if (str == "C" || str == "c")
    {
        return TimeSignature{4, 4};
    }
    // Strictly "<digits> / <digits>" (spaces allowed around the slash).
    const auto slash = str.find('/');
    if (slash == std::string::npos)
    {
        return std::nullopt;
    }
    const int n = detail::parse_small_number(str.substr(0, slash), 3);
    const int d = detail::parse_small_number(str.substr(slash + 1), 3);
    if (n >= 1 && n <= 32 && (d == 1 || d == 2 || d == 4 || d == 8 || d == 16 || d == 32))
    {
        return TimeSignature{n, d};
    }
    return std::nullopt;
}

Rational Event::effective_whole_notes() const
{
    Rational r = duration.whole_notes();
    if (tuplet.active())
    {
        r = r * Rational(tuplet.normal, tuplet.actual);
    }
    return r;
}

Rational Event::effective_quarter_beats() const
{
    return effective_whole_notes() * Rational(4, 1);
}

void Event::sort_notes()
{
    std::sort(notes.begin(), notes.end(),
              [](const Note& a, const Note& b)
              {
                  // Total order (also over the forced-natural flag), so chords with repeated notes
                  // always come out in the same order.
                  return std::tuple(a.pitch.diatonic_index(), a.pitch.alter, a.pitch.force_accidental) <
                         std::tuple(b.pitch.diatonic_index(), b.pitch.alter, b.pitch.force_accidental);
              });
}

int Score::measure_count() const
{
    int m = 0;
    for (const auto& st : staves)
    {
        m = std::max(m, static_cast<int>(st.measures.size()));
    }
    return m;
}

void Score::ensure_non_empty()
{
    if (staves.empty())
    {
        Staff s;
        s.clef = default_clef;
        s.instrument = default_instrument;
        Measure m;
        Event rest;
        rest.is_rest = true;
        rest.is_whole_measure_rest = true;
        rest.duration.base = DurationBase::Whole;
        m.events.push_back(rest);
        s.measures.push_back(std::move(m));
        staves.push_back(std::move(s));
    }
    else
    {
        for (auto& st : staves)
        {
            if (st.measures.empty())
            {
                Measure m;
                Event rest;
                rest.is_rest = true;
                rest.is_whole_measure_rest = true;
                rest.duration.base = DurationBase::Whole;
                m.events.push_back(rest);
                st.measures.push_back(std::move(m));
            }
        }
    }
}

void Score::relink_ties()
{
    for (auto& staff : staves)
    {
        std::vector<Pitch> active_ties;
        for (auto& measure : staff.measures)
        {
            for (auto& ev : measure.events)
            {
                if (ev.is_rest)
                {
                    active_ties.clear();
                    continue;
                }
                std::vector<Pitch> next_ties;
                for (auto& note : ev.notes)
                {
                    note.tie_end = (std::find(active_ties.begin(), active_ties.end(), note.pitch) != active_ties.end());
                    if (note.tie_start)
                    {
                        next_ties.push_back(note.pitch);
                    }
                }
                active_ties = std::move(next_ties);
            }
        }
    }
}

double Score::measure_quarter_beats(size_t measure_idx) const
{
    double max_beats = 0.0;
    for (size_t staff_idx = 0; staff_idx < staves.size(); ++staff_idx)
    {
        const TimeSignature ts = effective_time(staff_idx, measure_idx);
        double staff_beats = 0.0;
        if (measure_idx < staves[staff_idx].measures.size())
        {
            for (const auto& ev : staves[staff_idx].measures[measure_idx].events)
            {
                staff_beats += ev.is_whole_measure_rest ? ts.measure_quarter_beats().to_double()
                                                        : ev.effective_quarter_beats().to_double();
            }
        }
        if (staff_beats <= 1e-4)
        {
            staff_beats = ts.measure_quarter_beats().to_double();
        }
        max_beats = std::max(max_beats, staff_beats);
    }
    return (max_beats > 1e-4) ? max_beats : time_sig.measure_quarter_beats().to_double();
}

Clef Score::effective_clef(size_t staff_idx, size_t measure_idx) const
{
    if (staff_idx >= staves.size())
    {
        return default_clef;
    }
    Clef c = staves[staff_idx].clef;
    const size_t limit = std::min(measure_idx + 1, staves[staff_idx].measures.size());
    for (size_t i = 0; i < limit; ++i)
    {
        if (staves[staff_idx].measures[i].clef_change.has_value())
        {
            c = *staves[staff_idx].measures[i].clef_change;
        }
    }
    return c;
}

KeySignature Score::effective_key(size_t staff_idx, size_t measure_idx) const
{
    KeySignature k = key_sig;
    if (staff_idx >= staves.size())
    {
        return k;
    }
    const size_t limit = std::min(measure_idx + 1, staves[staff_idx].measures.size());
    for (size_t i = 0; i < limit; ++i)
    {
        if (staves[staff_idx].measures[i].key_change.has_value())
        {
            k = *staves[staff_idx].measures[i].key_change;
        }
    }
    return k;
}

TimeSignature Score::effective_time(size_t staff_idx, size_t measure_idx) const
{
    TimeSignature t = time_sig;
    if (staff_idx >= staves.size())
    {
        return t;
    }
    const size_t limit = std::min(measure_idx + 1, staves[staff_idx].measures.size());
    for (size_t i = 0; i < limit; ++i)
    {
        if (staves[staff_idx].measures[i].time_change.has_value())
        {
            t = *staves[staff_idx].measures[i].time_change;
        }
    }
    return t;
}

int Score::effective_tempo(size_t staff_idx, size_t measure_idx) const
{
    int bpm = tempo_bpm;
    if (staff_idx >= staves.size())
    {
        return bpm;
    }
    const size_t limit = std::min(measure_idx + 1, staves[staff_idx].measures.size());
    for (size_t i = 0; i < limit; ++i)
    {
        if (staves[staff_idx].measures[i].tempo_change.has_value())
        {
            bpm = *staves[staff_idx].measures[i].tempo_change;
        }
    }
    return std::clamp(bpm, detail::kMinTempo, detail::kMaxTempo);
}

int Score::clef_bottom_line_diatonic(Clef clef)
{
    switch (clef)
    {
    case Clef::Treble:
        return 4 * 7 + static_cast<int>(Step::E); // E4
    case Clef::Bass:
        return 2 * 7 + static_cast<int>(Step::G); // G2
    case Clef::Alto:
        return 3 * 7 + static_cast<int>(Step::F); // F3 (middle line = C4)
    case Clef::Tenor:
        return 3 * 7 + static_cast<int>(Step::D); // D3 (4th line = C4)
    }
    return 4 * 7 + static_cast<int>(Step::E);
}

int Score::pitch_to_staff_pos(const Pitch& p, Clef clef)
{
    return p.diatonic_index() - clef_bottom_line_diatonic(clef);
}

Pitch Score::staff_pos_to_pitch(int staff_pos, Clef clef, const KeySignature& key)
{
    Pitch p = Pitch::from_diatonic(clef_bottom_line_diatonic(clef) + staff_pos);
    p.alter = key.default_alter(p.step);
    return p;
}

const char* clef_to_string(Clef c)
{
    switch (c)
    {
    case Clef::Treble:
        return "treble";
    case Clef::Bass:
        return "bass";
    case Clef::Alto:
        return "alto";
    case Clef::Tenor:
        return "tenor";
    }
    return "treble";
}

std::optional<Clef> clef_from_string(const std::string& s)
{
    const std::string low = detail::to_lower(s);
    if (low == "treble" || low == "g" || low == "violin")
    {
        return Clef::Treble;
    }
    if (low == "bass" || low == "f")
    {
        return Clef::Bass;
    }
    if (low == "alto" || low == "c")
    {
        return Clef::Alto;
    }
    if (low == "tenor")
    {
        return Clef::Tenor;
    }
    return std::nullopt;
}

const char* dynamic_to_string(Dynamic d)
{
    switch (d)
    {
    case Dynamic::PP:
        return "pp";
    case Dynamic::P:
        return "p";
    case Dynamic::MP:
        return "mp";
    case Dynamic::MF:
        return "mf";
    case Dynamic::F:
        return "f";
    case Dynamic::FF:
        return "ff";
    case Dynamic::None:
        return "";
    }
    return "";
}

std::optional<Dynamic> dynamic_from_string(const std::string& s)
{
    const std::string low = detail::to_lower(s);
    if (low == "pp")
    {
        return Dynamic::PP;
    }
    if (low == "p")
    {
        return Dynamic::P;
    }
    if (low == "mp")
    {
        return Dynamic::MP;
    }
    if (low == "mf")
    {
        return Dynamic::MF;
    }
    if (low == "f")
    {
        return Dynamic::F;
    }
    if (low == "ff")
    {
        return Dynamic::FF;
    }
    return std::nullopt;
}

const char* instrument_to_string(InstrumentPreset p)
{
    switch (p)
    {
    case InstrumentPreset::Piano:
        return "piano";
    case InstrumentPreset::ElectricPiano:
        return "epiano";
    case InstrumentPreset::Organ:
        return "organ";
    case InstrumentPreset::Plucked:
        return "plucked";
    case InstrumentPreset::Harpsichord:
        return "harpsichord";
    case InstrumentPreset::SoftSine:
        return "sine";
    }
    return "piano";
}

std::optional<InstrumentPreset> instrument_from_string(const std::string& s)
{
    const std::string low = detail::to_lower(s);
    if (low == "piano")
    {
        return InstrumentPreset::Piano;
    }
    if (low == "epiano" || low == "electric_piano" || low == "rhodes")
    {
        return InstrumentPreset::ElectricPiano;
    }
    if (low == "organ")
    {
        return InstrumentPreset::Organ;
    }
    if (low == "plucked" || low == "guitar" || low == "harp" || low == "strings")
    {
        return InstrumentPreset::Plucked;
    }
    if (low == "harpsichord")
    {
        return InstrumentPreset::Harpsichord;
    }
    if (low == "sine" || low == "soft" || low == "softsine")
    {
        return InstrumentPreset::SoftSine;
    }
    return std::nullopt;
}

const char* barline_to_takt(Barline b)
{
    switch (b)
    {
    case Barline::Normal:
        return "|";
    case Barline::Double:
        return "||";
    case Barline::Final:
        return "|]";
    case Barline::RepeatStart:
        return "|:";
    case Barline::RepeatEnd:
        return ":|";
    case Barline::RepeatBoth:
        return ":|:";
    }
    return "|";
}

Score make_sample_blank(int measures)
{
    Score sc;
    sc.title = "Untitled Piece";
    sc.composer = "";
    sc.tempo_bpm = 110;
    sc.time_sig = {4, 4};
    sc.key_sig = {0, false};
    sc.default_clef = Clef::Treble;

    Staff st;
    st.clef = Clef::Treble;
    for (int i = 0; i < std::max(1, measures); ++i)
    {
        Measure m;
        Event rest;
        rest.is_rest = true;
        rest.is_whole_measure_rest = true;
        rest.duration.base = DurationBase::Whole;
        m.events.push_back(rest);
        if (i + 1 == measures)
        {
            m.end_barline = Barline::Final;
        }
        st.measures.push_back(std::move(m));
    }
    sc.staves.push_back(std::move(st));
    return sc;
}

} // namespace takt
