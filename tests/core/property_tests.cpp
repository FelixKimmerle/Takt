// Property tests: exhaustive loops over small domains (pitches, clefs, keys) and seeded random
// scores. A failure message includes the seed, so the case can be replayed.

#include "score.hpp"
#include "takt_format.hpp"
#include "test_support.hpp"

#include <array>
#include <cmath>
#include <random>
#include <string>

namespace
{

using namespace takt;
using takt::test::check;

constexpr std::array<Clef, 4> kClefs = {Clef::Treble, Clef::Bass, Clef::Alto, Clef::Tenor};

} // namespace

TAKT_TEST(pitch_staff_position_roundtrip)
{
    for (const Clef clef : kClefs)
    {
        for (int fifths = -7; fifths <= 7; ++fifths)
        {
            const KeySignature key{fifths, false};
            for (int pos = -14; pos <= 22; ++pos)
            {
                const Pitch p = Score::staff_pos_to_pitch(pos, clef, key);
                const std::string where = std::string(clef_to_string(clef)) + " key " + std::to_string(fifths) +
                                          " pos " + std::to_string(pos);
                check(Score::pitch_to_staff_pos(p, clef) == pos, where + ": staff position round-trips");
                check(p.alter == key.default_alter(p.step), where + ": pitch follows the key signature");
            }
        }
    }
}

TAKT_TEST(pitch_numbers_are_consistent)
{
    constexpr std::array<int, 7> kSemitones = {0, 2, 4, 5, 7, 9, 11};
    for (int diatonic = -14; diatonic <= 70; ++diatonic)
    {
        check(Pitch::from_diatonic(diatonic).diatonic_index() == diatonic, "diatonic index round-trips");
    }
    for (int octave = 0; octave <= 8; ++octave)
    {
        for (int step = 0; step < 7; ++step)
        {
            for (int alter = -2; alter <= 2; ++alter)
            {
                Pitch p = Pitch::from_diatonic(octave * 7 + step, alter);
                const int midi = 12 * (octave + 1) + kSemitones[static_cast<size_t>(step)] + alter;
                check(p.midi_note() == midi, p.to_string() + ": MIDI number");
                check(std::abs(p.frequency_hz() - 440.0 * std::pow(2.0, (midi - 69) / 12.0)) < 1e-6,
                      p.to_string() + ": frequency");

                // Notation round-trip through the parser.
                const ParseResult parsed = parse_takt("| " + p.to_string() + "/4 |]\n");
                const bool ok = parsed.ok && !parsed.score.staves.empty() &&
                                !parsed.score.staves[0].measures[0].events.empty() &&
                                parsed.score.staves[0].measures[0].events[0].notes[0].pitch == p;
                check(ok, p.to_string() + ": parses back to the same pitch");
            }
        }
    }
}

TAKT_TEST(key_and_time_signature_roundtrip)
{
    for (int fifths = -7; fifths <= 7; ++fifths)
    {
        for (const bool minor : {false, true})
        {
            const KeySignature key{fifths, minor};
            const auto parsed = KeySignature::parse(key.to_string());
            check(parsed && parsed->fifths == fifths && parsed->minor == minor,
                  "key " + key.to_string() + " round-trips");
        }
    }
    for (int num = 1; num <= 16; ++num)
    {
        for (const int den : {1, 2, 4, 8, 16, 32})
        {
            const TimeSignature ts{num, den};
            const auto parsed = TimeSignature::parse(ts.to_string());
            check(parsed && parsed->num == num && parsed->den == den, "time " + ts.to_string() + " round-trips");
        }
    }
}

TAKT_TEST(rational_sums_stay_exact_and_never_overflow)
{
    check(Rational(1, 3) + Rational(1, 6) == Rational(1, 2), "1/3 + 1/6");
    check(Rational(3, 4) - Rational(1, 4) == Rational(1, 2), "3/4 - 1/4");
    check(Rational(2, 3) * Rational(3, 8) == Rational(1, 4), "2/3 * 3/8");
    check(Rational(1, 12) < Rational(1, 8) && Rational(1, 8) >= Rational(1, 12), "ordering");

    // Every tuplet ratio and duration in one "measure": the exact denominator (lcm of 2..32 times
    // powers of two) no longer fits an int. The sum must stay close instead of overflowing
    // (which UBSan reports; the fuzzer found it).
    Rational sum;
    double expected = 0.0;
    for (int actual = 2; actual <= 32; ++actual)
    {
        for (int normal = 1; normal < actual; ++normal)
        {
            for (const int base : {4, 8, 16, 32, 64, 128})
            {
                const Rational step = Rational(normal, actual) * Rational(1, base);
                sum += step;
                expected += static_cast<double>(normal) / actual / base;
            }
        }
    }
    check(sum.den > 0, "denominator stays positive");
    check(std::abs(sum.to_double() - expected) < 1e-3 * expected,
          "sum " + std::to_string(sum.to_double()) + " close to " + std::to_string(expected));
}

namespace
{

// A random but valid score: several staves and measures with notes, chords, rests, tuplets,
// articulations, dynamics, slurs, ties, lyrics (including characters that need escaping) and
// inline time/key/clef/tempo changes.
Score random_score(std::mt19937& rng)
{
    auto pick = [&](int lo, int hi)
    {
        return std::uniform_int_distribution<int>(lo, hi)(rng);
    };
    auto chance = [&](int percent)
    {
        return pick(1, 100) <= percent;
    };
    constexpr std::array<DurationBase, 6> kBases = {DurationBase::Whole,     DurationBase::Half,
                                                    DurationBase::Quarter,   DurationBase::Eighth,
                                                    DurationBase::Sixteenth, DurationBase::ThirtySecond};
    const std::array<std::string, 8> kLyrics = {"la", "Al-", "le", "Grü-", "ße", "\"quoted\"", "back\\slash", "日本"};

    Score score;
    score.title = chance(50) ? "Random Title" : "Ünïcödé \"Title\"";
    score.composer = chance(50) ? "" : "Someone";
    score.tempo_bpm = pick(40, 200);
    score.time_sig = {pick(2, 7), chance(70) ? 4 : 8};
    score.key_sig = {pick(-7, 7), chance(30)};

    auto random_pitch = [&](int diatonic)
    {
        Pitch p = Pitch::from_diatonic(diatonic, pick(-2, 2));
        p.force_accidental = p.alter == 0 && chance(10);
        return p;
    };
    auto random_duration = [&]()
    {
        return Duration{kBases[static_cast<size_t>(pick(0, 5))], pick(0, 100) < 20 ? pick(1, 2) : 0};
    };

    const int staves = pick(1, 3);
    const int measures = pick(1, 6);
    for (int si = 0; si < staves; ++si)
    {
        Staff staff;
        staff.name = "Staff " + std::to_string(si + 1);
        staff.clef = kClefs[static_cast<size_t>(pick(0, 3))];
        for (int mi = 0; mi < measures; ++mi)
        {
            Measure m;
            if (chance(10))
            {
                m.key_change = KeySignature{pick(-7, 7), false};
            }
            if (chance(10))
            {
                m.time_change = TimeSignature{pick(2, 6), 4};
            }
            if (chance(10))
            {
                m.clef_change = kClefs[static_cast<size_t>(pick(0, 3))];
            }
            if (chance(10))
            {
                m.tempo_change = pick(40, 200);
            }
            m.end_barline = chance(15) ? static_cast<Barline>(pick(1, 5)) : Barline::Normal;

            if (chance(8))
            {
                Event rest;
                rest.is_rest = true;
                rest.is_whole_measure_rest = true;
                m.events.push_back(rest);
                staff.measures.push_back(std::move(m));
                continue;
            }
            const int events = pick(1, 6);
            for (int ei = 0; ei < events; ++ei)
            {
                if (chance(10)) // a triplet group
                {
                    const int id = score.next_tuplet_id++;
                    for (int k = 0; k < 3; ++k)
                    {
                        Event ev;
                        ev.duration = {DurationBase::Eighth, 0};
                        ev.tuplet = {3, 2, id};
                        ev.notes.push_back({random_pitch(pick(21, 42))});
                        m.events.push_back(ev);
                    }
                    continue;
                }
                Event ev;
                ev.duration = random_duration();
                if (chance(15))
                {
                    ev.is_rest = true;
                }
                else
                {
                    const int base = pick(14, 49);
                    const int chord = chance(25) ? pick(2, 4) : 1;
                    for (int n = 0; n < chord; ++n)
                    {
                        ev.notes.push_back({random_pitch(base + 2 * n)});
                    }
                    ev.articulations = static_cast<uint8_t>(chance(20) ? pick(1, 15) : 0);
                    ev.slur_start = chance(8);
                    ev.slur_end = !ev.slur_start && chance(8);
                    if (chance(25))
                    {
                        ev.lyric = kLyrics[static_cast<size_t>(pick(0, 7))];
                    }
                    if (chance(10) && ev.notes.size() == 1)
                    {
                        ev.notes[0].tie_start = true; // relink_ties() decides whether it connects
                    }
                }
                ev.dynamic = chance(10) ? static_cast<Dynamic>(pick(1, 6)) : Dynamic::None;
                m.events.push_back(ev);
            }
            staff.measures.push_back(std::move(m));
        }
        // ":|:" always opens the next measure with a repeat start (that is how the text reads back).
        for (size_t mi = 1; mi < staff.measures.size(); ++mi)
        {
            if (staff.measures[mi - 1].end_barline == Barline::RepeatBoth)
            {
                staff.measures[mi].start_barline = Barline::RepeatStart;
            }
        }
        score.staves.push_back(std::move(staff));
    }
    score.relink_ties();
    return score;
}

} // namespace

TAKT_TEST(random_scores_roundtrip_through_text)
{
    const int scores = takt::test::iterations(1000);
    int failures = 0;
    for (unsigned seed = 1; seed <= static_cast<unsigned>(scores) && failures < 3; ++seed)
    {
        std::mt19937 rng(seed);
        const Score score = random_score(rng);
        const std::string text = serialize_takt(score);
        const ParseResult parsed = parse_takt(text);
        const std::string seed_msg = "seed " + std::to_string(seed);
        if (!parsed.ok)
        {
            check(false, seed_msg + ": serialized score does not parse: " + parsed.errors[0].message + " at line " +
                             std::to_string(parsed.errors[0].line) + "\n" + text);
            ++failures;
            continue;
        }
        const std::string again = serialize_takt(parsed.score);
        if (again != text)
        {
            check(false,
                  seed_msg + ": serialize(parse(text)) differs from text:" + takt::test::first_difference(text, again));
            ++failures;
            continue;
        }
        const FormatResult formatted = format_takt_source(text);
        if (!formatted.ok || serialize_takt(parse_takt(formatted.text).score) != text)
        {
            check(false, seed_msg + ": formatting changes the score");
            ++failures;
        }
        else if (const FormatResult twice = format_takt_source(formatted.text); !twice.ok || twice.changed)
        {
            check(false, seed_msg + ": formatter is not idempotent" +
                             takt::test::first_difference(formatted.text, twice.text));
            ++failures;
        }
    }
}
