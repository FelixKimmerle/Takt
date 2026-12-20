#pragma once

#include <cstdint>
#include <numeric>
#include <optional>
#include <string>
#include <vector>

namespace takt
{

// Exact rational fraction used for all musical timing (durations, dots, tuplets, time signatures)
// so triplets (1/12 whole note) and compound meters never accumulate floating-point drift.
struct Rational
{
    int num = 0;
    int den = 1;

    constexpr Rational() = default;
    constexpr Rational(int n, int d = 1) : num(n), den(d)
    {
        normalize();
    }

    constexpr void normalize()
    {
        if (den == 0)
        {
            den = 1;
        }
        if (den < 0)
        {
            num = -num;
            den = -den;
        }
        const int g = std::gcd(num < 0 ? -num : num, den);
        if (g > 1)
        {
            num /= g;
            den /= g;
        }
    }

    constexpr double to_double() const
    {
        return static_cast<double>(num) / static_cast<double>(den);
    }

    // Arithmetic runs in 64 bits (products of two ints cannot overflow there) and is exact
    // whenever the reduced result fits an int again.
    constexpr Rational operator+(const Rational& o) const
    {
        return from_wide(wide(num) * o.den + wide(o.num) * den, wide(den) * o.den);
    }
    constexpr Rational operator-(const Rational& o) const
    {
        return from_wide(wide(num) * o.den - wide(o.num) * den, wide(den) * o.den);
    }
    constexpr Rational operator*(const Rational& o) const
    {
        return from_wide(wide(num) * o.num, wide(den) * o.den);
    }
    constexpr Rational operator/(const Rational& o) const
    {
        return from_wide(wide(num) * o.den, wide(den) * o.num);
    }
    constexpr Rational& operator+=(const Rational& o)
    {
        *this = *this + o;
        return *this;
    }
    constexpr bool operator==(const Rational& o) const
    {
        return num == o.num && den == o.den;
    }
    constexpr bool operator!=(const Rational& o) const
    {
        return !(*this == o);
    }
    constexpr bool operator<(const Rational& o) const
    {
        return wide(num) * o.den < wide(o.num) * den;
    }
    constexpr bool operator<=(const Rational& o) const
    {
        return wide(num) * o.den <= wide(o.num) * den;
    }
    constexpr bool operator>(const Rational& o) const
    {
        return wide(num) * o.den > wide(o.num) * den;
    }
    constexpr bool operator>=(const Rational& o) const
    {
        return wide(num) * o.den >= wide(o.num) * den;
    }

  private:
    static constexpr int64_t wide(int v)
    {
        return v;
    }

    // Reduces a 64-bit fraction. Only absurd inputs (dozens of different tuplet ratios in one
    // measure) leave the int range; those are rounded to a fine fixed grid instead of overflowing.
    static constexpr Rational from_wide(int64_t n, int64_t d)
    {
        if (d == 0)
        {
            d = 1;
        }
        if (d < 0)
        {
            n = -n;
            d = -d;
        }
        const int64_t g = std::gcd(n < 0 ? -n : n, d);
        if (g > 1)
        {
            n /= g;
            d /= g;
        }
        constexpr int64_t kIntMax = 2147483647;
        if (n >= -kIntMax && n <= kIntMax && d <= kIntMax)
        {
            return Rational(static_cast<int>(n), static_cast<int>(d));
        }
        constexpr int kGrid = 2 * 2 * 2 * 2 * 2 * 2 * 2 * 2 * 2 * 3 * 3 * 5 * 7; // 1/128 notes, dots, tuplets
        const double scaled = static_cast<double>(n) / static_cast<double>(d) * kGrid;
        const double limit = static_cast<double>(kIntMax - 1);
        const double clamped = scaled < -limit ? -limit : (scaled > limit ? limit : scaled);
        return Rational(static_cast<int>(clamped < 0 ? clamped - 0.5 : clamped + 0.5), kGrid);
    }
};

enum class Step : uint8_t
{
    C = 0,
    D = 1,
    E = 2,
    F = 3,
    G = 4,
    A = 5,
    B = 6
};

struct Pitch
{
    Step step = Step::C;
    int octave = 4; // Middle C = C4
    int alter = 0;  // -2 = bb, -1 = b, 0 = natural, +1 = #, +2 = ##
    bool force_accidental = false;

    int diatonic_index() const
    {
        return octave * 7 + static_cast<int>(step);
    }

    static Pitch from_diatonic(int diatonic, int alter_val = 0)
    {
        int oct = diatonic / 7;
        int rem = diatonic % 7;
        if (rem < 0)
        {
            rem += 7;
            oct -= 1;
        }
        Pitch p;
        p.step = static_cast<Step>(rem);
        p.octave = oct;
        p.alter = alter_val;
        return p;
    }

    int midi_note() const;
    double frequency_hz() const;
    std::string to_string() const;

    bool operator==(const Pitch& o) const
    {
        return step == o.step && octave == o.octave && alter == o.alter;
    }
    bool operator!=(const Pitch& o) const
    {
        return !(*this == o);
    }
};

enum class DurationBase : uint8_t
{
    Whole = 1,
    Half = 2,
    Quarter = 4,
    Eighth = 8,
    Sixteenth = 16,
    ThirtySecond = 32
};

struct Duration
{
    DurationBase base = DurationBase::Quarter;
    int dots = 0; // 0, 1, or 2

    Rational whole_notes() const;
    Rational quarter_beats() const;
    int beam_level() const; // 0 for >= quarter, 1 for 8th, 2 for 16th, 3 for 32nd
};

struct TupletSpec
{
    int actual = 1;   // e.g., 3
    int normal = 1;   // e.g., 2
    int group_id = 0; // 0 = not in a tuplet

    bool active() const
    {
        return group_id > 0 && actual > 1 && normal > 0;
    }
};

enum class Clef : uint8_t
{
    Treble = 0,
    Bass,
    Alto,
    Tenor
};

struct KeySignature
{
    int fifths = 0; // -7..+7 (negative = flats, positive = sharps)
    bool minor = false;

    int default_alter(Step s) const;
    std::string to_string() const;
    static std::optional<KeySignature> parse(const std::string& str);
};

struct TimeSignature
{
    int num = 4;
    int den = 4;

    Rational measure_whole_notes() const
    {
        return Rational(num, den);
    }
    Rational measure_quarter_beats() const
    {
        return Rational(num * 4, den);
    }
    std::string to_string() const;
    static std::optional<TimeSignature> parse(const std::string& str);
};

enum class Barline : uint8_t
{
    Normal = 0,
    Double,
    Final,
    RepeatStart,
    RepeatEnd,
    RepeatBoth
};

enum Articulation : uint8_t
{
    ArticNone = 0,
    ArticStaccato = 1 << 0,
    ArticAccent = 1 << 1,
    ArticTenuto = 1 << 2,
    ArticFermata = 1 << 3,
};

enum class Dynamic : uint8_t
{
    None = 0,
    PP,
    P,
    MP,
    MF,
    F,
    FF
};

enum class InstrumentPreset : uint8_t
{
    Piano = 0,
    ElectricPiano,
    Organ,
    Plucked,
    Harpsichord,
    SoftSine
};

struct Note
{
    Pitch pitch;
    bool tie_start = false;
    bool tie_end = false;
};

struct Event
{
    bool is_rest = false;
    bool is_whole_measure_rest = false;
    std::vector<Note> notes; // 1 note = single note, >1 = chord (accord); empty if rest
    Duration duration;
    TupletSpec tuplet;
    uint8_t articulations = ArticNone;
    Dynamic dynamic = Dynamic::None;
    bool slur_start = false;
    bool slur_end = false;
    std::string lyric; // optional syllable / word beneath the note (trailing '-' draws a centered hyphen)

    Rational effective_whole_notes() const;
    Rational effective_quarter_beats() const;
    void sort_notes();
};

struct Measure
{
    std::vector<Event> events;
    std::optional<TimeSignature> time_change;
    std::optional<KeySignature> key_change;
    std::optional<Clef> clef_change;
    std::optional<int> tempo_change;
    Barline start_barline = Barline::Normal;
    Barline end_barline = Barline::Normal;
    // 1-based .takt source line the measure's content starts on (-1 if not parsed from text).
    // Lets visual edits rewrite the source while keeping comments and line grouping.
    int source_line = -1;
};

struct Staff
{
    std::string name;
    Clef clef = Clef::Treble;
    InstrumentPreset instrument = InstrumentPreset::Piano;
    std::vector<Measure> measures;
};

struct Score
{
    std::string title = "Untitled";
    std::string subtitle;
    std::string composer;
    int tempo_bpm = 120;
    TimeSignature time_sig{4, 4};
    KeySignature key_sig{0, false};
    Clef default_clef = Clef::Treble;
    InstrumentPreset default_instrument = InstrumentPreset::Piano;
    std::vector<Staff> staves;

    int next_tuplet_id = 1;

    int measure_count() const;
    void ensure_non_empty();

    // Synchronizes `tie_end` flags across measures so every `tie_start` connects to
    // the matching pitch in the immediately following event on the same staff.
    void relink_ties();

    // Canonical quarter-note duration of measure column `measure_idx` across all staves.
    double measure_quarter_beats(size_t measure_idx) const;

    // Effective context at (staff_idx, measure_idx)
    Clef effective_clef(size_t staff_idx, size_t measure_idx) const;
    KeySignature effective_key(size_t staff_idx, size_t measure_idx) const;
    TimeSignature effective_time(size_t staff_idx, size_t measure_idx) const;
    int effective_tempo(size_t staff_idx, size_t measure_idx) const;

    // Staff position: 0 = bottom staff line, 1 = first space, 2 = second line, ..., 8 = top staff line
    static int clef_bottom_line_diatonic(Clef clef);
    static int pitch_to_staff_pos(const Pitch& p, Clef clef);
    static Pitch staff_pos_to_pitch(int staff_pos, Clef clef, const KeySignature& key);
};

// Enum string helpers
const char* clef_to_string(Clef c);
std::optional<Clef> clef_from_string(const std::string& s);
const char* dynamic_to_string(Dynamic d);
std::optional<Dynamic> dynamic_from_string(const std::string& s);
const char* instrument_to_string(InstrumentPreset p);
std::optional<InstrumentPreset> instrument_from_string(const std::string& s);
const char* barline_to_takt(Barline b);

// Built-in sample scores
Score make_sample_ode_to_joy();
Score make_sample_piano_nocturne();
Score make_sample_alle_meine_entchen();
Score make_sample_jingle_bells();
Score make_sample_blank(int measures = 4);

} // namespace takt
