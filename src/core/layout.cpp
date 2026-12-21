#include "layout.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <utility>

namespace takt
{
namespace
{

// Engraving coordinate convention:
//   - Page coordinates are in points (pt, 1 pt = 1/72 in), origin at top-left (x right, y down).
//   - 1 staff space = `sp` pt; a 5-line staff is 4*sp tall.
//   - Per the SMuFL specification (Bravura), music font em-size = 4*sp, so noteheads are 1*sp tall
//     and clef/accidental/rest glyph origins align directly onto their reference staff lines.
//   - `staff_pos` counts diatonic steps from the bottom staff line (0 = bottom line, 2 = 2nd line,
//     4 = middle line, 6 = 4th line, 8 = top line).

constexpr int kSharpStaffPos[4][7] = {
    {8, 5, 9, 6, 3, 7, 4}, // Treble: F5 C5 G5 D5 A4 E5 B4
    {6, 3, 7, 4, 1, 5, 2}, // Bass:   F3 C3 G3 D3 A2 E3 B2
    {7, 4, 8, 5, 2, 6, 3}, // Alto
    {2, 6, 3, 7, 4, 8, 5}, // Tenor
};

constexpr int kFlatStaffPos[4][7] = {
    {4, 7, 3, 6, 2, 5, 1},  // Treble: B4 E5 A4 D5 G4 C5 F4
    {2, 5, 1, 4, 0, 3, -1}, // Bass:   B2 E3 A2 D3 G2 C3 F2
    {3, 6, 2, 5, 1, 4, 0},  // Alto
    {5, 8, 4, 7, 3, 6, 2},  // Tenor
};

inline float y_for_staff_pos(float staff_bottom_y, float sp, int staff_pos)
{
    return staff_bottom_y - static_cast<float>(staff_pos) * (0.5f * sp);
}

uint32_t clef_codepoint(Clef clef)
{
    switch (clef)
    {
    case Clef::Treble:
        return smufl::kGClef;
    case Clef::Bass:
        return smufl::kFClef;
    case Clef::Alto:
    case Clef::Tenor:
        return smufl::kCClef;
    }
    return smufl::kGClef;
}

int clef_anchor_pos(Clef clef)
{
    switch (clef)
    {
    case Clef::Treble:
        return 2; // G4 line
    case Clef::Bass:
        return 6; // F3 line
    case Clef::Alto:
        return 4; // C4 middle line
    case Clef::Tenor:
        return 6; // C4 fourth line
    }
    return 2;
}

uint32_t accidental_codepoint(int alter)
{
    switch (alter)
    {
    case -2:
        return smufl::kAccDoubleFlat;
    case -1:
        return smufl::kAccFlat;
    case 0:
        return smufl::kAccNatural;
    case 1:
        return smufl::kAccSharp;
    case 2:
        return smufl::kAccDoubleSharp;
    default:
        return smufl::kAccNatural;
    }
}

uint32_t notehead_codepoint(DurationBase base)
{
    switch (base)
    {
    case DurationBase::Whole:
        return smufl::kNoteheadWhole;
    case DurationBase::Half:
        return smufl::kNoteheadHalf;
    default:
        return smufl::kNoteheadBlack;
    }
}

uint32_t rest_codepoint(DurationBase base)
{
    switch (base)
    {
    case DurationBase::Whole:
        return smufl::kRestWhole;
    case DurationBase::Half:
        return smufl::kRestHalf;
    case DurationBase::Quarter:
        return smufl::kRestQuarter;
    case DurationBase::Eighth:
        return smufl::kRest8th;
    case DurationBase::Sixteenth:
        return smufl::kRest16th;
    case DurationBase::ThirtySecond:
        return smufl::kRest32nd;
    }
    return smufl::kRestQuarter;
}

uint32_t flag_codepoint(DurationBase base, bool stem_up)
{
    switch (base)
    {
    case DurationBase::Eighth:
        return stem_up ? smufl::kFlag8thUp : smufl::kFlag8thDown;
    case DurationBase::Sixteenth:
        return stem_up ? smufl::kFlag16thUp : smufl::kFlag16thDown;
    case DurationBase::ThirtySecond:
        return stem_up ? smufl::kFlag32ndUp : smufl::kFlag32ndDown;
    default:
        return 0;
    }
}

uint32_t dynamic_codepoint(Dynamic dyn)
{
    switch (dyn)
    {
    case Dynamic::PP:
        return smufl::kDynPP;
    case Dynamic::P:
        return smufl::kDynPiano;
    case Dynamic::MP:
        return smufl::kDynMP;
    case Dynamic::MF:
        return smufl::kDynMF;
    case Dynamic::F:
        return smufl::kDynForte;
    case Dynamic::FF:
        return smufl::kDynFF;
    case Dynamic::None:
        return 0;
    }
    return 0;
}

void emit_text(PageDrawList& page, const FontBundle& fonts, FontKind kind, const std::string& utf8, float x, float y,
               float size_pt, ColorRGBA color, float align = 0.0f)
{
    const FontFace& face = fonts.get(kind);
    if (!face.is_loaded() || utf8.empty())
    {
        return;
    }
    const float total_width = face.measure_text(utf8, size_pt);
    float cursor_x = x - total_width * align;
    size_t byte_idx = 0;
    while (byte_idx < utf8.size())
    {
        const uint32_t codepoint = decode_utf8_next(utf8, byte_idx);
        const uint32_t glyph_id = face.glyph_index(codepoint);
        if (glyph_id != 0)
        {
            page.glyphs.push_back(GlyphCmd{kind, glyph_id, cursor_x, y, size_pt, color});
        }
        cursor_x += face.advance_width(glyph_id, size_pt);
    }
}

void emit_music_glyph(PageDrawList& page, const FontBundle& fonts, uint32_t codepoint, float x, float y, float size_pt,
                      ColorRGBA color)
{
    const uint32_t glyph_id = fonts.music.glyph_index(codepoint);
    if (glyph_id != 0)
    {
        page.glyphs.push_back(GlyphCmd{FontKind::Music, glyph_id, x, y, size_pt, color});
    }
}

// Centers the glyph's ink on x. Bravura's articulations and fermatas start at their origin, so
// drawing them at the note's center would put them to its right.
void emit_music_glyph_centered(PageDrawList& page, const FontBundle& fonts, uint32_t codepoint, float x_center, float y,
                               float size_pt, ColorRGBA color)
{
    const GlyphBox box = fonts.music.glyph_bbox(fonts.music.glyph_index(codepoint), size_pt);
    emit_music_glyph(page, fonts, codepoint, x_center - 0.5f * (box.x0 + box.x1), y, size_pt, color);
}

void emit_rect(PageDrawList& page, float x0, float y0, float x1, float y1, ColorRGBA color)
{
    QuadCmd quad;
    quad.x[0] = x0;
    quad.y[0] = y0;
    quad.x[1] = x1;
    quad.y[1] = y0;
    quad.x[2] = x1;
    quad.y[2] = y1;
    quad.x[3] = x0;
    quad.y[3] = y1;
    quad.color = color;
    page.quads.push_back(quad);
}

void emit_barline(PageDrawList& page, Barline barline, float x, float y_top, float y_bottom, float sp, ColorRGBA color,
                  bool draw_repeat_dots, const std::vector<float>& staff_bottoms)
{
    const float thin = 0.16f * sp;
    const float thick = 0.48f * sp;
    const float gap = 0.45f * sp;

    auto draw_dots = [&](float dot_x)
    {
        if (!draw_repeat_dots)
        {
            return;
        }
        const float radius = 0.22f * sp;
        for (float staff_bot : staff_bottoms)
        {
            const float y1 = y_for_staff_pos(staff_bot, sp, 3);
            const float y2 = y_for_staff_pos(staff_bot, sp, 5);
            emit_rect(page, dot_x - radius, y1 - radius, dot_x + radius, y1 + radius, color);
            emit_rect(page, dot_x - radius, y2 - radius, dot_x + radius, y2 + radius, color);
        }
    };

    switch (barline)
    {
    case Barline::Normal:
        page.lines.push_back(LineCmd{x, y_top, x, y_bottom, thin, color});
        break;
    case Barline::Double:
        page.lines.push_back(LineCmd{x - gap, y_top, x - gap, y_bottom, thin, color});
        page.lines.push_back(LineCmd{x, y_top, x, y_bottom, thin, color});
        break;
    case Barline::Final:
        page.lines.push_back(LineCmd{x - thick - gap, y_top, x - thick - gap, y_bottom, thin, color});
        emit_rect(page, x - thick, y_top, x, y_bottom, color);
        break;
    case Barline::RepeatStart:
        emit_rect(page, x, y_top, x + thick, y_bottom, color);
        page.lines.push_back(LineCmd{x + thick + gap, y_top, x + thick + gap, y_bottom, thin, color});
        draw_dots(x + thick + gap + 0.7f * sp);
        break;
    case Barline::RepeatEnd:
        draw_dots(x - thick - gap - 0.7f * sp);
        page.lines.push_back(LineCmd{x - thick - gap, y_top, x - thick - gap, y_bottom, thin, color});
        emit_rect(page, x - thick, y_top, x, y_bottom, color);
        break;
    case Barline::RepeatBoth:
        draw_dots(x - thick - gap - 0.7f * sp);
        page.lines.push_back(LineCmd{x - thick - gap, y_top, x - thick - gap, y_bottom, thin, color});
        emit_rect(page, x - thick * 0.5f, y_top, x + thick * 0.5f, y_bottom, color);
        page.lines.push_back(LineCmd{x + thick + gap, y_top, x + thick + gap, y_bottom, thin, color});
        draw_dots(x + thick + gap + 0.7f * sp);
        break;
    }
}

void emit_time_signature(PageDrawList& page, const FontBundle& fonts, const TimeSignature& time_sig, float x_center,
                         float staff_bottom_y, float sp, ColorRGBA color)
{
    const float em = 4.0f * sp;
    auto draw_number = [&](int value, int anchor_pos)
    {
        const std::string digits = std::to_string(value);
        float total_width = 0.0f;
        for (char digit : digits)
        {
            const uint32_t glyph_id = fonts.music.glyph_index(smufl::kTimeSig0 + static_cast<uint32_t>(digit - '0'));
            total_width += fonts.music.advance_width(glyph_id, em);
        }
        float cursor_x = x_center - total_width * 0.5f;
        const float y = y_for_staff_pos(staff_bottom_y, sp, anchor_pos);
        for (char digit : digits)
        {
            const uint32_t cp = smufl::kTimeSig0 + static_cast<uint32_t>(digit - '0');
            const uint32_t glyph_id = fonts.music.glyph_index(cp);
            if (glyph_id != 0)
            {
                page.glyphs.push_back(GlyphCmd{FontKind::Music, glyph_id, cursor_x, y, em, color});
                cursor_x += fonts.music.advance_width(glyph_id, em);
            }
        }
    };
    draw_number(time_sig.num, 6);
    draw_number(time_sig.den, 2);
}

float key_signature_width(const KeySignature& key_sig, float sp)
{
    const int accidental_count = std::min(7, std::abs(key_sig.fifths));
    return (accidental_count > 0) ? (static_cast<float>(accidental_count) * 0.95f * sp + 0.6f * sp) : 0.0f;
}

float emit_key_signature(PageDrawList& page, const FontBundle& fonts, const KeySignature& key_sig, Clef clef, float x,
                         float staff_bottom_y, float sp, ColorRGBA color)
{
    const int accidental_count = std::min(7, std::abs(key_sig.fifths));
    if (accidental_count == 0)
    {
        return x;
    }
    const float em = 4.0f * sp;
    const int clef_idx = static_cast<int>(clef);
    const uint32_t cp = (key_sig.fifths > 0) ? smufl::kAccSharp : smufl::kAccFlat;
    for (int i = 0; i < accidental_count; ++i)
    {
        const int staff_pos = (key_sig.fifths > 0) ? kSharpStaffPos[clef_idx][i] : kFlatStaffPos[clef_idx][i];
        emit_music_glyph(page, fonts, cp, x, y_for_staff_pos(staff_bottom_y, sp, staff_pos), em, color);
        x += 0.95f * sp;
    }
    return x + 0.6f * sp;
}

constexpr float kLyricFontSizePt = 9.5f;

struct ParsedLyric
{
    std::string display;
    bool hyphen_after = false;
};

ParsedLyric parse_lyric_display(const std::string& raw)
{
    if (raw.size() > 1 && raw.back() == '-')
    {
        return {raw.substr(0, raw.size() - 1), true};
    }
    return {raw, false};
}

// Sublinear engraving spacing weight so whole notes do not stretch 8x wider than eighths,
// expanded cleanly when a lyric syllable requires wider horizontal clearance.
float event_spacing_weight(const Event& ev, const FontBundle& fonts, float sp)
{
    float weight = 3.2f;
    if (!ev.is_whole_measure_rest)
    {
        const double beats = ev.effective_quarter_beats().to_double();
        weight = static_cast<float>(std::pow(std::max(0.125, beats), 0.58)) * 2.6f;
        if (!ev.is_rest && ev.notes.size() > 1)
        {
            weight += 0.35f;
        }
        weight = std::max(1.15f, weight);
    }
    if (!ev.lyric.empty())
    {
        const ParsedLyric parsed = parse_lyric_display(ev.lyric);
        const float text_w = fonts.text.measure_text(parsed.display, kLyricFontSizePt);
        const float pad = parsed.hyphen_after ? (2.0f * sp) : (1.5f * sp);
        const float lyric_weight = (text_w + pad) / std::max(1.0f, 1.95f * sp);
        weight = std::max(weight, lyric_weight);
    }
    return weight;
}

void emit_slur_or_tie(PageDrawList& page, float x0, float y0, float x1, float y1, bool curve_up, float sp,
                      ColorRGBA color, bool is_tie, float min_lift = 0.0f)
{
    const float dx = std::max(1.0f, x1 - x0);
    const float lift =
        std::max(min_lift, std::clamp(dx * (is_tie ? 0.18f : 0.22f), sp * 0.8f, sp * (is_tie ? 1.8f : 2.8f)));
    const float dir = curve_up ? -1.0f : 1.0f;
    const float cx0 = x0 + dx * 0.28f;
    const float cx1 = x0 + dx * 0.72f;
    const float cy0 = y0 + (y1 - y0) * 0.28f + dir * lift;
    const float cy1 = y0 + (y1 - y0) * 0.72f + dir * lift;
    const float thick = (is_tie ? 0.22f : 0.24f) * sp;

    page.curves.push_back(BezierStrokeCmd{x0, y0, cx0, cy0, cx1, cy1, x1, y1, thick, color});
    // Second slightly offset pass creates a classical tapered midpoint.
    page.curves.push_back(
        BezierStrokeCmd{x0, y0, cx0, cy0 + dir * 0.14f * sp, cx1, cy1 + dir * 0.14f * sp, x1, y1, thick * 0.8f, color});
}

// Returns the beat-group bucket used for automatic beaming in the given meter.
int beam_group_index(double local_beat, const TimeSignature& time_sig)
{
    double group_beats = 1.0;
    if (time_sig.den == 8 && (time_sig.num % 3 == 0) && time_sig.num >= 6)
    {
        group_beats = 1.5; // compound meter (6/8, 9/8, 12/8): group by dotted quarter
    }
    else if (time_sig.den == 2)
    {
        group_beats = 2.0; // cut time / alla breve
    }
    else if (time_sig.num == 4 && time_sig.den == 4)
    {
        group_beats = 2.0; // group up to half-bar (4 eighths) in 4/4
    }
    return static_cast<int>(std::floor((local_beat + 1e-4) / group_beats));
}

// ---- Intermediate engraving structures ----

struct MeasureColumnMetrics
{
    std::vector<double> beat_start;
    std::vector<double> beat_duration;
    std::vector<float> min_width;
    double total_beats = 0.0;
};

struct SystemPlan
{
    size_t measure_start = 0;
    size_t measure_end = 0; // exclusive
    float header_width = 0.0f;
    std::vector<float> column_widths;
};

struct PlacedNoteGeom
{
    size_t note_idx = 0;
    int staff_pos = 0;
    float cx = 0.0f;
    float cy = 0.0f;
    float head_x = 0.0f;
    float head_w = 0.0f;
    bool offset_side = false;
    bool show_accidental = false;
    int acc_alter = 0;
    float acc_x = 0.0f;
};

struct PlacedEventGeom
{
    size_t event_idx = 0;
    float x = 0.0f;
    double local_beat = 0.0;
    double beat_start = 0.0;
    double beat_end = 0.0;
    bool stem_up = true;
    float stem_x = 0.0f;
    float stem_y_start = 0.0f;
    float stem_y_tip = 0.0f;
    bool beamed = false;
    std::vector<PlacedNoteGeom> notes;
};

struct OpenTie
{
    Pitch pitch;
    size_t page_idx = 0;
    size_t system_idx = 0;
    float x = 0.0f;
    float y = 0.0f;
    bool curve_up = true;
};

struct OpenSlur
{
    bool active = false;
    size_t page_idx = 0;
    size_t system_idx = 0;
    float x = 0.0f;
    float y = 0.0f;
    bool curve_up = true;
};

struct PlacedLyricItem
{
    float x_center = 0.0f;
    float text_w = 0.0f;
    std::string display;
    bool hyphen_after = false;
};

// ---- Pass 1: Measure beat timeline and minimum horizontal widths ----

MeasureColumnMetrics compute_measure_metrics(const Score& score, const FontBundle& fonts, float sp)
{
    const size_t num_staves = score.staves.size();
    const size_t num_measures = static_cast<size_t>(score.measure_count());

    MeasureColumnMetrics metrics;
    metrics.beat_start.resize(num_measures, 0.0);
    metrics.beat_duration.resize(num_measures, 4.0);
    metrics.min_width.resize(num_measures, 0.0f);

    double running_beat = 0.0;
    for (size_t measure_idx = 0; measure_idx < num_measures; ++measure_idx)
    {
        metrics.beat_start[measure_idx] = running_beat;
        const double col_beats = score.measure_quarter_beats(measure_idx);
        float max_width = 10.0f * sp;

        for (size_t staff_idx = 0; staff_idx < num_staves; ++staff_idx)
        {
            const auto& staff = score.staves[staff_idx];
            float width = 2.6f * sp;

            if (measure_idx < staff.measures.size())
            {
                const auto& measure = staff.measures[measure_idx];
                if (measure.clef_change && measure_idx > 0)
                {
                    width += 3.2f * sp;
                }
                if (measure.key_change && measure_idx > 0)
                {
                    width += key_signature_width(*measure.key_change, sp) + 0.8f * sp;
                }
                if (measure.time_change && measure_idx > 0)
                {
                    width += 3.0f * sp;
                }
                if (measure.events.empty())
                {
                    width += 8.0f * sp;
                }
                else
                {
                    for (const auto& ev : measure.events)
                    {
                        width += event_spacing_weight(ev, fonts, sp) * 1.95f * sp;
                    }
                }
            }
            max_width = std::max(max_width, width);
        }

        metrics.beat_duration[measure_idx] = col_beats;
        metrics.min_width[measure_idx] = max_width;
        running_beat += col_beats;
    }

    metrics.total_beats = running_beat;
    return metrics;
}

// ---- Pass 2: Greedy system breaking & horizontal justification ----

std::vector<SystemPlan> plan_systems(const Score& score, const MeasureColumnMetrics& metrics, float content_width,
                                     float sp)
{
    const size_t num_staves = score.staves.size();
    const size_t num_measures = metrics.min_width.size();
    std::vector<SystemPlan> plans;

    size_t cur_measure = 0;
    while (cur_measure < num_measures)
    {
        const bool is_first_system = plans.empty();
        float max_key_width = 0.0f;
        for (size_t staff_idx = 0; staff_idx < num_staves; ++staff_idx)
        {
            max_key_width =
                std::max(max_key_width, key_signature_width(score.effective_key(staff_idx, cur_measure), sp));
        }

        const float clef_width = 4.0f * sp;
        const float time_width = is_first_system ? 3.4f * sp : 0.0f;
        const float header_width = 1.0f * sp + clef_width + max_key_width + time_width + 1.2f * sp;
        const float available_width = std::max(60.0f, content_width - header_width);

        size_t end_measure = cur_measure;
        float sum_width = 0.0f;
        while (end_measure < num_measures)
        {
            const float mw = metrics.min_width[end_measure];
            if (end_measure > cur_measure && sum_width + mw > available_width)
            {
                break;
            }
            sum_width += mw;
            ++end_measure;
        }
        if (end_measure == cur_measure)
        {
            end_measure = cur_measure + 1;
            sum_width = metrics.min_width[cur_measure];
        }

        SystemPlan plan;
        plan.measure_start = cur_measure;
        plan.measure_end = end_measure;
        plan.header_width = header_width;

        const bool is_last_system = (end_measure == num_measures);
        const bool justify = (!is_last_system) || (sum_width >= available_width * 0.58f) || is_first_system;
        const float target_width = justify ? available_width : std::min(available_width, sum_width * 1.15f);
        const float scale = (sum_width > 1e-3f) ? (target_width / sum_width) : 1.0f;

        for (size_t m = cur_measure; m < end_measure; ++m)
        {
            plan.column_widths.push_back(metrics.min_width[m] * scale);
        }
        plans.push_back(std::move(plan));
        cur_measure = end_measure;
    }

    return plans;
}

// ---- Pass 2b: Vertical extents per staff within one system ----
//
// Estimates, in staff spaces, how far a staff's ink reaches above its top line and below its bottom
// line across the measures of one system. This mirrors the placement rules of pass 6 (notehead,
// stem, articulation and dynamic offsets) closely enough that staves can be packed tightly instead
// of using one fixed worst-case gap. Lyrics only reserve space on systems where the staff has any.

constexpr float kLyricAscentSp = 1.5f;  // lyric glyphs above the baseline (9.5pt text at sp = 5pt)
constexpr float kLyricDescentSp = 0.6f; // descenders (g, j, p, y) and the comma below the baseline
constexpr float kLyricClearanceSp = 0.6f;
constexpr float kDynamicDescentSp = 0.5f;

struct StaffVerticalExtent
{
    float above_sp = 0.0f;          // ink above the top staff line
    float below_sp = 0.0f;          // ink below the bottom staff line (without lyrics)
    bool has_lyrics = false;        // any syllable on this staff within the system
    float lyric_baseline_sp = 0.0f; // lyric baseline offset below the bottom line
    float total_below_sp() const    // ink below the bottom line including lyrics
    {
        return has_lyrics ? (lyric_baseline_sp + kLyricDescentSp) : below_sp;
    }
};

StaffVerticalExtent estimate_staff_extent(const Score& score, size_t staff_idx, size_t measure_start,
                                          size_t measure_end)
{
    constexpr float kStemSp = 3.4f;      // matches the unbeamed stem length of pass 6
    constexpr float kBeamSlackSp = 0.5f; // beams may lengthen stems slightly
    constexpr float kHeadHalfSp = 0.6f;
    const auto& staff = score.staves[staff_idx];

    StaffVerticalExtent ext;
    for (size_t measure_idx = measure_start; measure_idx < measure_end && measure_idx < staff.measures.size();
         ++measure_idx)
    {
        const Clef clef = score.effective_clef(staff_idx, measure_idx);
        for (const auto& ev : staff.measures[measure_idx].events)
        {
            ext.has_lyrics = ext.has_lyrics || !ev.lyric.empty();
            if (ev.is_rest || ev.notes.empty())
            {
                continue;
            }

            int min_pos = 999;
            int max_pos = -999;
            for (const auto& note : ev.notes)
            {
                const int staff_pos = Score::pitch_to_staff_pos(note.pitch, clef);
                min_pos = std::min(min_pos, staff_pos);
                max_pos = std::max(max_pos, staff_pos);
            }
            // Staff position 0 is the bottom line, 8 the top line, one step is half a staff space.
            float top_sp = static_cast<float>(max_pos) * 0.5f + kHeadHalfSp;
            float bottom_sp = static_cast<float>(min_pos) * 0.5f - kHeadHalfSp;
            const bool stem_up = (4 - min_pos) > (max_pos - 4);
            if (ev.duration.base != DurationBase::Whole)
            {
                if (stem_up)
                {
                    top_sp = std::max(top_sp, static_cast<float>(max_pos) * 0.5f + kStemSp + kBeamSlackSp);
                }
                else
                {
                    bottom_sp = std::min(bottom_sp, static_cast<float>(min_pos) * 0.5f - kStemSp - kBeamSlackSp);
                }
            }

            float above = std::max(0.0f, top_sp - 4.0f);
            float below = std::max(0.0f, -bottom_sp);
            if (ev.articulations != ArticNone)
            {
                // Articulations sit opposite the stem; fermatas always go above.
                (stem_up ? below : above) += 1.6f;
                if (ev.articulations & ArticFermata)
                {
                    above += 2.2f;
                }
            }
            if (ev.dynamic != Dynamic::None)
            {
                below = below + 2.8f + kDynamicDescentSp;
            }
            ext.above_sp = std::max(ext.above_sp, above);
            ext.below_sp = std::max(ext.below_sp, below);
        }
    }
    if (ext.has_lyrics)
    {
        ext.lyric_baseline_sp = std::max(3.2f, ext.below_sp + kLyricClearanceSp + kLyricAscentSp);
    }
    return ext;
}

// Vertical spacing, in staff spaces. Gaps grow from these minimums when the content needs it.
constexpr float kMinStaffGapSp = 7.0f;   // bottom line of one staff to top line of the next (grand staff)
constexpr float kMinSystemGapSp = 8.0f;  // last staff of a system to the first staff of the next
constexpr float kStaffPaddingSp = 1.5f;  // clearance between ink of neighbouring staves
constexpr float kSystemPaddingSp = 2.5f; // clearance between ink of neighbouring systems
constexpr float kChromeAboveSp = 3.0f;   // measure numbers and tempo marks above the first staff

struct SystemVerticalPlan
{
    std::vector<StaffVerticalExtent> extents;
    std::vector<float> staff_gaps; // gap below staff i in points (unused for the last staff)
    float height = 0.0f;           // top line of the first staff to bottom line of the last, in points
    float above_first_sp = 0.0f;   // room needed above the first staff, including measure numbers
};

SystemVerticalPlan plan_system_vertical(const Score& score, const SystemPlan& plan, float sp)
{
    const size_t num_staves = score.staves.size();
    SystemVerticalPlan out;
    out.extents.resize(num_staves);
    out.staff_gaps.assign(num_staves, 0.0f);
    for (size_t si = 0; si < num_staves; ++si)
    {
        out.extents[si] = estimate_staff_extent(score, si, plan.measure_start, plan.measure_end);
    }
    out.height = static_cast<float>(num_staves) * 4.0f * sp;
    for (size_t si = 0; si + 1 < num_staves; ++si)
    {
        const float needed_sp = out.extents[si].total_below_sp() + out.extents[si + 1].above_sp + kStaffPaddingSp;
        out.staff_gaps[si] = std::max(kMinStaffGapSp, needed_sp) * sp;
        out.height += out.staff_gaps[si];
    }
    out.above_first_sp = std::max(kChromeAboveSp, out.extents.front().above_sp);
    return out;
}

// ---- Pass 3: Page title header & system chrome (staves, brace, clefs, keys, time sig) ----

float emit_page_header(PageDrawList& page, const Score& score, const FontBundle& fonts, const LayoutOptions& opt,
                       float page_width, float cursor_y)
{
    if (!score.title.empty())
    {
        emit_text(page, fonts, FontKind::Text, score.title, page_width * 0.5f, cursor_y + 18.0f, 20.0f, opt.ink, 0.5f);
        cursor_y += 24.0f;
    }
    if (!score.subtitle.empty())
    {
        emit_text(page, fonts, FontKind::Text, score.subtitle, page_width * 0.5f, cursor_y + 11.0f, 11.5f, opt.muted,
                  0.5f);
        cursor_y += 16.0f;
    }
    if (!score.composer.empty())
    {
        emit_text(page, fonts, FontKind::Text, score.composer, page_width - opt.margin_right, cursor_y + 10.0f, 11.0f,
                  opt.ink, 1.0f);
        cursor_y += 16.0f;
    }
    return cursor_y + 18.0f;
}

void emit_system_chrome(PageDrawList& page, const Score& score, const FontBundle& fonts, const LayoutOptions& opt,
                        const SystemPlan& plan, size_t system_idx, float sys_x0, float sys_x1,
                        const std::vector<float>& staff_tops, const std::vector<float>& staff_bots, float sp)
{
    const size_t num_staves = score.staves.size();
    const float em = 4.0f * sp;
    const float y_sys_top = staff_tops.front();
    const float y_sys_bot = staff_bots.back();

    // Five staff lines per staff
    const float staff_line_thick = 0.13f * sp;
    for (size_t staff_idx = 0; staff_idx < num_staves; ++staff_idx)
    {
        for (int line_idx = 0; line_idx < 5; ++line_idx)
        {
            const float ly = staff_bots[staff_idx] - static_cast<float>(line_idx) * sp;
            page.lines.push_back(LineCmd{sys_x0, ly, sys_x1, ly, staff_line_thick, opt.ink});
        }
    }

    // Left connecting barline and grand-staff curly brace
    page.lines.push_back(LineCmd{sys_x0, y_sys_top, sys_x0, y_sys_bot, 0.2f * sp, opt.ink});
    if (num_staves > 1)
    {
        const float bx = sys_x0 - 0.55f * sp;
        const float mid_y = 0.5f * (y_sys_top + y_sys_bot);
        const float brace_w = 1.15f * sp;
        page.curves.push_back(BezierStrokeCmd{
            bx, y_sys_top, bx - brace_w * 1.1f, y_sys_top + (mid_y - y_sys_top) * 0.25f, bx + brace_w * 0.35f,
            mid_y - (mid_y - y_sys_top) * 0.2f, bx - brace_w, mid_y, 0.24f * sp, opt.ink});
        page.curves.push_back(BezierStrokeCmd{
            bx - brace_w, mid_y, bx + brace_w * 0.35f, mid_y + (y_sys_bot - mid_y) * 0.2f, bx - brace_w * 1.1f,
            y_sys_bot - (y_sys_bot - mid_y) * 0.25f, bx, y_sys_bot, 0.24f * sp, opt.ink});
    }

    // Initial tempo marking above system 0
    if (system_idx == 0)
    {
        const float tempo_y = y_sys_top - 2.6f * sp;
        emit_music_glyph(page, fonts, smufl::kMetNoteQuarterUp, sys_x0 + plan.header_width * 0.5f, tempo_y, em * 0.65f,
                         opt.ink);
        emit_text(page, fonts, FontKind::Text, " = " + std::to_string(score.tempo_bpm),
                  sys_x0 + plan.header_width * 0.5f + 1.1f * sp, tempo_y, 9.5f, opt.ink);
    }

    // Measure number on continuation systems
    if (opt.show_measure_numbers && system_idx > 0)
    {
        emit_text(page, fonts, FontKind::Sans, std::to_string(plan.measure_start + 1), sys_x0, y_sys_top - 1.4f * sp,
                  8.0f, opt.muted);
    }

    // Clefs, key signatures, and (on first system) time signatures
    for (size_t staff_idx = 0; staff_idx < num_staves; ++staff_idx)
    {
        const Clef clef = score.effective_clef(staff_idx, plan.measure_start);
        const KeySignature key_sig = score.effective_key(staff_idx, plan.measure_start);
        const TimeSignature time_sig = score.effective_time(staff_idx, plan.measure_start);

        float header_x = sys_x0 + 0.8f * sp;
        emit_music_glyph(page, fonts, clef_codepoint(clef), header_x,
                         y_for_staff_pos(staff_bots[staff_idx], sp, clef_anchor_pos(clef)), em, opt.ink);
        header_x += 4.0f * sp;
        header_x = emit_key_signature(page, fonts, key_sig, clef, header_x, staff_bots[staff_idx], sp, opt.ink);

        if (system_idx == 0)
        {
            emit_time_signature(page, fonts, time_sig, header_x + 1.55f * sp, staff_bots[staff_idx], sp, opt.ink);
        }
    }
}

// ---- Pass 4: Place events, chord second-offsets, and staggered accidentals inside a measure ----

std::vector<PlacedEventGeom> place_measure_events(const Measure& measure, const MeasureHit& mhit, Clef clef,
                                                  const KeySignature& key_sig, const TimeSignature& time_sig,
                                                  const FontBundle& fonts, float nh_black_w, float nh_whole_w)
{
    const float sp = mhit.sp;
    const float stem_w = 0.14f * sp;

    std::vector<float> weights(measure.events.size());
    float total_weight = 0.0f;
    for (size_t event_idx = 0; event_idx < measure.events.size(); ++event_idx)
    {
        weights[event_idx] = event_spacing_weight(measure.events[event_idx], fonts, sp);
        total_weight += weights[event_idx];
    }

    const float avail_width = std::max(sp * 4.0f, mhit.content_x1 - mhit.content_x0);
    std::vector<PlacedEventGeom> geoms(measure.events.size());
    std::map<int, int> bar_accidentals; // diatonic index -> active chromatic alteration in this bar
    float accum_weight = 0.0f;
    double local_beat = 0.0;

    for (size_t event_idx = 0; event_idx < measure.events.size(); ++event_idx)
    {
        const auto& ev = measure.events[event_idx];
        auto& geom = geoms[event_idx];
        geom.event_idx = event_idx;
        geom.local_beat = local_beat;
        geom.beat_start = mhit.beat_start + local_beat;

        const double ev_beats = ev.is_whole_measure_rest ? time_sig.measure_quarter_beats().to_double()
                                                         : ev.effective_quarter_beats().to_double();
        geom.beat_end = geom.beat_start + ev_beats;
        local_beat += ev_beats;

        if (measure.events.size() == 1 && ev.is_whole_measure_rest)
        {
            geom.x = 0.5f * (mhit.content_x0 + mhit.content_x1);
        }
        else
        {
            const float slot_anchor = ev.lyric.empty() ? 0.32f : 0.45f;
            geom.x = mhit.content_x0 +
                     (accum_weight + weights[event_idx] * slot_anchor) / std::max(0.01f, total_weight) * avail_width;
        }
        accum_weight += weights[event_idx];

        if (ev.is_rest || ev.notes.empty())
        {
            continue;
        }

        // Stem direction: note furthest from middle line (pos = 4) decides; ties go down.
        int min_pos = 999;
        int max_pos = -999;
        for (const auto& note : ev.notes)
        {
            const int staff_pos = Score::pitch_to_staff_pos(note.pitch, clef);
            min_pos = std::min(min_pos, staff_pos);
            max_pos = std::max(max_pos, staff_pos);
        }
        geom.stem_up = ((4 - min_pos) > (max_pos - 4));

        const float head_w = (ev.duration.base == DurationBase::Whole) ? nh_whole_w : nh_black_w;
        geom.notes.resize(ev.notes.size());

        for (size_t note_idx = 0; note_idx < ev.notes.size(); ++note_idx)
        {
            auto& note_geom = geom.notes[note_idx];
            const Pitch& pitch = ev.notes[note_idx].pitch;
            note_geom.note_idx = note_idx;
            note_geom.staff_pos = Score::pitch_to_staff_pos(pitch, clef);
            note_geom.head_w = head_w;
            note_geom.cy = y_for_staff_pos(mhit.y_bottom, sp, note_geom.staff_pos);
            note_geom.cx = geom.x;
            note_geom.head_x = geom.x - head_w * 0.5f;

            const int diatonic = pitch.diatonic_index();
            const int expected_alt =
                bar_accidentals.count(diatonic) ? bar_accidentals[diatonic] : key_sig.default_alter(pitch.step);
            if (pitch.alter != expected_alt || pitch.force_accidental)
            {
                note_geom.show_accidental = true;
                note_geom.acc_alter = pitch.alter;
                bar_accidentals[diatonic] = pitch.alter;
            }
        }

        // Offset colliding adjacent seconds in chords to the opposite side of the stem.
        if (geom.notes.size() > 1)
        {
            if (geom.stem_up)
            {
                for (size_t ni = 1; ni < geom.notes.size(); ++ni)
                {
                    if (!geom.notes[ni - 1].offset_side && geom.notes[ni].staff_pos - geom.notes[ni - 1].staff_pos == 1)
                    {
                        geom.notes[ni].offset_side = true;
                        geom.notes[ni].cx += head_w - stem_w;
                        geom.notes[ni].head_x += head_w - stem_w;
                    }
                }
            }
            else
            {
                for (size_t ni = geom.notes.size() - 1; ni > 0; --ni)
                {
                    if (!geom.notes[ni].offset_side && geom.notes[ni].staff_pos - geom.notes[ni - 1].staff_pos == 1)
                    {
                        geom.notes[ni - 1].offset_side = true;
                        geom.notes[ni - 1].cx -= head_w - stem_w;
                        geom.notes[ni - 1].head_x -= head_w - stem_w;
                    }
                }
            }
        }

        // Stagger accidentals horizontally when vertically within a sixth (5 staff steps).
        float base_acc_x = geom.x - head_w * 0.5f - 1.15f * sp;
        for (const auto& note_geom : geom.notes)
        {
            if (note_geom.offset_side && !geom.stem_up)
            {
                base_acc_x = std::min(base_acc_x, note_geom.head_x - 1.15f * sp);
            }
        }
        std::vector<std::pair<int, float>> placed_accs;
        for (int ni = static_cast<int>(geom.notes.size()) - 1; ni >= 0; --ni)
        {
            auto& note_geom = geom.notes[static_cast<size_t>(ni)];
            if (!note_geom.show_accidental)
            {
                continue;
            }
            float acc_x = base_acc_x;
            bool collided = true;
            while (collided)
            {
                collided = false;
                for (const auto& [prev_pos, prev_x] : placed_accs)
                {
                    if (std::abs(prev_pos - note_geom.staff_pos) < 5 && std::abs(prev_x - acc_x) < 0.95f * sp)
                    {
                        acc_x -= 1.05f * sp;
                        collided = true;
                        break;
                    }
                }
            }
            note_geom.acc_x = acc_x;
            placed_accs.push_back({note_geom.staff_pos, acc_x});
        }
    }

    return geoms;
}

// ---- Pass 5: Automatic beat/tuplet beaming ----

void layout_and_emit_beams(PageDrawList& page, const Measure& measure, std::vector<PlacedEventGeom>& geoms,
                           const TimeSignature& time_sig, float nh_black_w, float sp, ColorRGBA ink)
{
    struct BeamGroup
    {
        size_t start = 0;
        size_t end = 0; // inclusive
    };
    std::vector<BeamGroup> groups;

    size_t idx = 0;
    while (idx < measure.events.size())
    {
        const auto& ev = measure.events[idx];
        if (ev.is_rest || ev.duration.beam_level() == 0)
        {
            ++idx;
            continue;
        }
        const int beat_grp = beam_group_index(geoms[idx].local_beat, time_sig);
        const int tuplet_id = ev.tuplet.group_id;
        size_t run_end = idx;
        while (run_end + 1 < measure.events.size())
        {
            const auto& next_ev = measure.events[run_end + 1];
            if (next_ev.is_rest || next_ev.duration.beam_level() == 0)
            {
                break;
            }
            if (tuplet_id != next_ev.tuplet.group_id)
            {
                break;
            }
            if (tuplet_id == 0 && beam_group_index(geoms[run_end + 1].local_beat, time_sig) != beat_grp)
            {
                break;
            }
            ++run_end;
        }
        if (run_end > idx)
        {
            groups.push_back({idx, run_end});
            for (size_t k = idx; k <= run_end; ++k)
            {
                geoms[k].beamed = true;
            }
        }
        idx = run_end + 1;
    }

    const float stem_w = 0.14f * sp;
    const float beam_thick = 0.48f * sp;
    const float beam_step = 0.72f * sp;

    for (const auto& group : groups)
    {
        int min_pos = 999;
        int max_pos = -999;
        int max_level = 1;
        for (size_t k = group.start; k <= group.end; ++k)
        {
            max_level = std::max(max_level, measure.events[k].duration.beam_level());
            for (const auto& note_geom : geoms[k].notes)
            {
                min_pos = std::min(min_pos, note_geom.staff_pos);
                max_pos = std::max(max_pos, note_geom.staff_pos);
            }
        }

        const bool stem_up = ((4 - min_pos) > (max_pos - 4));
        for (size_t k = group.start; k <= group.end; ++k)
        {
            geoms[k].stem_up = stem_up;
            geoms[k].stem_x = stem_up ? (geoms[k].x + nh_black_w * 0.5f - stem_w * 0.5f)
                                      : (geoms[k].x - nh_black_w * 0.5f + stem_w * 0.5f);
        }

        const float x0 = geoms[group.start].stem_x;
        const float x1 = geoms[group.end].stem_x;
        const float min_stem_len = (3.1f + 0.55f * static_cast<float>(max_level - 1)) * sp;

        const auto& first_outer = stem_up ? geoms[group.start].notes.back() : geoms[group.start].notes.front();
        const auto& last_outer = stem_up ? geoms[group.end].notes.back() : geoms[group.end].notes.front();
        float y0 = first_outer.cy + (stem_up ? -min_stem_len : min_stem_len);
        float y1 = last_outer.cy + (stem_up ? -min_stem_len : min_stem_len);

        // Clamp beam slope so steep melodic leaps stay engraved cleanly.
        const float dx = std::max(1.0f, x1 - x0);
        const float slope = std::clamp((y1 - y0) / dx, -0.22f, 0.22f);
        const float mid_y = 0.5f * (y0 + y1);
        y0 = mid_y - slope * dx * 0.5f;
        y1 = mid_y + slope * dx * 0.5f;

        // Push the beam line away if any interior note has too short a stem.
        for (size_t k = group.start; k <= group.end; ++k)
        {
            const float t = (geoms[k].stem_x - x0) / dx;
            const float beam_y = y0 + t * (y1 - y0);
            const float ref_y = stem_up ? geoms[k].notes.back().cy : geoms[k].notes.front().cy;
            if (stem_up)
            {
                const float required_y = ref_y - min_stem_len * 0.88f;
                if (beam_y > required_y)
                {
                    const float shift = beam_y - required_y;
                    y0 -= shift;
                    y1 -= shift;
                }
            }
            else
            {
                const float required_y = ref_y + min_stem_len * 0.88f;
                if (beam_y < required_y)
                {
                    const float shift = required_y - beam_y;
                    y0 += shift;
                    y1 += shift;
                }
            }
        }

        for (size_t k = group.start; k <= group.end; ++k)
        {
            const float t = (geoms[k].stem_x - x0) / dx;
            geoms[k].stem_y_start = stem_up ? geoms[k].notes.front().cy : geoms[k].notes.back().cy;
            geoms[k].stem_y_tip = y0 + t * (y1 - y0);
        }

        const float inward = stem_up ? 1.0f : -1.0f;
        auto emit_beam_quad = [&](float bx0, float bx1, int level)
        {
            const float t0 = (bx0 - x0) / dx;
            const float t1 = (bx1 - x0) / dx;
            const float offset = inward * static_cast<float>(level - 1) * beam_step;
            const float by0 = y0 + t0 * (y1 - y0) + offset;
            const float by1 = y0 + t1 * (y1 - y0) + offset;
            const float dy = inward * beam_thick;

            QuadCmd quad;
            quad.x[0] = bx0;
            quad.y[0] = by0;
            quad.x[1] = bx1;
            quad.y[1] = by1;
            quad.x[2] = bx1;
            quad.y[2] = by1 + dy;
            quad.x[3] = bx0;
            quad.y[3] = by0 + dy;
            quad.color = ink;
            page.quads.push_back(quad);
        };

        for (int level = 1; level <= max_level; ++level)
        {
            size_t k = group.start;
            while (k <= group.end)
            {
                if (measure.events[k].duration.beam_level() < level)
                {
                    ++k;
                    continue;
                }
                size_t seg_end = k;
                while (seg_end + 1 <= group.end && measure.events[seg_end + 1].duration.beam_level() >= level)
                {
                    ++seg_end;
                }
                if (seg_end > k)
                {
                    emit_beam_quad(geoms[k].stem_x - stem_w * 0.5f, geoms[seg_end].stem_x + stem_w * 0.5f, level);
                }
                else
                {
                    // Fractional beamlet stub for isolated 16th/32nd notes.
                    const float stub = 1.25f * sp;
                    if (k == group.start)
                    {
                        emit_beam_quad(geoms[k].stem_x, geoms[k].stem_x + stub, level);
                    }
                    else
                    {
                        emit_beam_quad(geoms[k].stem_x - stub, geoms[k].stem_x, level);
                    }
                }
                k = seg_end + 1;
            }
        }
    }
}

// One arc of a slur within a system: from (x0, y0) to (x1, y1), high enough to clear the notes and
// stems in between. An end that continues on another system has no note of its own (`free0`,
// `free1`); it takes the height of the nearest note.
void emit_slur_part(SheetLayout& layout, size_t system_idx, size_t staff_idx, float x0, float y0, bool free0, float x1,
                    float y1, bool free1, bool curve_up, float sp, ColorRGBA ink)
{
    const float dir = curve_up ? -1.0f : 1.0f;
    struct Obstacle
    {
        float x = 0.0f;
        float y = 0.0f; // the arc has to pass beyond this
    };
    std::vector<Obstacle> obstacles;
    for (const EventHit& eh : layout.events)
    {
        if (eh.system_idx != system_idx || eh.staff_idx != staff_idx || eh.is_rest || eh.notes.empty() ||
            eh.x_center <= x0 || eh.x_center >= x1)
        {
            continue;
        }
        // The hit box spans the staff and everything beyond it (stems included), plus 0.8 sp.
        float y = (curve_up ? eh.notes.back().cy : eh.notes.front().cy) + dir * 1.0f * sp;
        for (const MeasureHit& mh : layout.measures)
        {
            if (mh.staff_idx == staff_idx && mh.measure_idx == eh.measure_idx)
            {
                const float edge = curve_up ? eh.y0 + 0.8f * sp : eh.y1 - 0.8f * sp;
                const float staff_edge = curve_up ? mh.y_top : mh.y_bottom;
                if ((edge - staff_edge) * dir > 0.01f)
                {
                    y = curve_up ? std::min(y, edge - 0.5f * sp) : std::max(y, edge + 0.5f * sp);
                }
                break;
            }
        }
        obstacles.push_back({eh.x_center, y});
    }
    if (!obstacles.empty())
    {
        y0 = free0 ? obstacles.front().y : y0;
        y1 = free1 ? obstacles.back().y : y1;
    }
    float lift = 0.0f;
    for (const Obstacle& o : obstacles)
    {
        // Height of the arc over its chord is about 3t(1-t) times the control point lift.
        const float t = std::clamp((o.x - x0) / std::max(1.0f, x1 - x0), 0.1f, 0.9f);
        const float chord_y = y0 + (y1 - y0) * t;
        lift = std::max(lift, (o.y - chord_y) * dir / (3.0f * t * (1.0f - t)));
    }
    constexpr float kMaxLiftSp = 7.0f; // keep out of the neighboring staves
    emit_slur_or_tie(layout.pages[layout.systems[system_idx].page_idx], x0, y0, x1, y1, curve_up, sp, ink, false,
                     std::min(lift, kMaxLiftSp * sp));
}

// Draws a slur from its open start to (x1, y1) in the current measure. Across line breaks every
// system in between gets its own part.
void emit_slur(SheetLayout& layout, const OpenSlur& slur, const MeasureHit& end, float x1, float y1, ColorRGBA ink)
{
    const float sp = end.sp;
    float x0 = slur.x;
    float y0 = slur.y;
    bool continued = false;
    for (size_t sys = slur.system_idx; sys < end.system_idx; ++sys)
    {
        emit_slur_part(layout, sys, end.staff_idx, x0, y0, continued, layout.systems[sys].x1 - 0.3f * sp, y0, true,
                       slur.curve_up, sp, ink);
        continued = true;
        for (const MeasureHit& mh : layout.measures)
        {
            if (mh.system_idx == sys + 1 && mh.staff_idx == end.staff_idx)
            {
                x0 = mh.content_x0 - 0.5f * sp;
                y0 = slur.curve_up ? mh.y_top - 1.0f * sp : mh.y_bottom + 1.0f * sp;
                break;
            }
        }
    }
    emit_slur_part(layout, end.system_idx, end.staff_idx, x0, continued ? y1 : y0, continued, x1, y1, false,
                   slur.curve_up, sp, ink);
}

// ---- Pass 6: Emit notes, rests, stems, flags, articulations, dynamics, ties, slurs & hitboxes ----

void emit_measure_events(PageDrawList& page, SheetLayout& layout, const Measure& measure,
                         std::vector<PlacedEventGeom>& geoms, const MeasureHit& mhit, const FontBundle& fonts,
                         const LayoutOptions& opt, float nh_black_w, std::vector<OpenTie>& staff_ties,
                         OpenSlur& staff_slur, std::vector<PlacedLyricItem>& staff_lyrics, float& staff_max_below_y)
{
    const float sp = mhit.sp;
    const float em = 4.0f * sp;
    const float stem_w = 0.14f * sp;

    for (size_t event_idx = 0; event_idx < measure.events.size(); ++event_idx)
    {
        const auto& ev = measure.events[event_idx];
        auto& geom = geoms[event_idx];

        EventHit hit;
        hit.page_idx = mhit.page_idx;
        hit.system_idx = mhit.system_idx;
        hit.staff_idx = mhit.staff_idx;
        hit.measure_idx = mhit.measure_idx;
        hit.event_idx = event_idx;
        hit.x_center = geom.x;
        hit.x0 = geom.x - 1.2f * sp;
        hit.x1 = geom.x + 1.2f * sp;
        hit.y0 = mhit.y_top;
        hit.y1 = mhit.y_bottom;
        hit.beat_start = geom.beat_start;
        hit.beat_end = geom.beat_end;
        hit.is_rest = ev.is_rest;

        if (ev.is_rest)
        {
            const DurationBase rest_base = ev.is_whole_measure_rest ? DurationBase::Whole : ev.duration.base;
            const uint32_t rest_cp = rest_codepoint(rest_base);
            const int rest_pos = (rest_base == DurationBase::Whole) ? 6 : 4;
            const float rest_y = y_for_staff_pos(mhit.y_bottom, sp, rest_pos);
            const float rest_w = fonts.music.advance_width(fonts.music.glyph_index(rest_cp), em);
            emit_music_glyph(page, fonts, rest_cp, geom.x - rest_w * 0.5f, rest_y, em, opt.ink);

            for (int dot = 0; dot < ev.duration.dots; ++dot)
            {
                emit_music_glyph(page, fonts, smufl::kAugmentationDot,
                                 geom.x + rest_w * 0.5f + (0.45f + static_cast<float>(dot) * 0.55f) * sp,
                                 y_for_staff_pos(mhit.y_bottom, sp, 5), em, opt.ink);
            }
            hit.y0 = mhit.y_top + 0.5f * sp;
            hit.y1 = mhit.y_bottom - 0.5f * sp;
            layout.events.push_back(std::move(hit));
            continue;
        }

        const uint32_t head_cp = notehead_codepoint(ev.duration.base);
        int min_pos = 999;
        int max_pos = -999;
        float min_y = 1e9f;
        float max_y = -1e9f;
        float right_edge = geom.x;

        for (size_t note_idx = 0; note_idx < geom.notes.size(); ++note_idx)
        {
            const auto& ng = geom.notes[note_idx];
            min_pos = std::min(min_pos, ng.staff_pos);
            max_pos = std::max(max_pos, ng.staff_pos);
            min_y = std::min(min_y, ng.cy);
            max_y = std::max(max_y, ng.cy);
            right_edge = std::max(right_edge, ng.head_x + ng.head_w);

            if (ng.show_accidental)
            {
                emit_music_glyph(page, fonts, accidental_codepoint(ng.acc_alter), ng.acc_x, ng.cy, em, opt.ink);
            }
            emit_music_glyph(page, fonts, head_cp, ng.head_x, ng.cy, em, opt.ink);

            // Augmentation dots sit in a staff space (nudge up 1 step if note is on a line).
            const int dot_pos = (ng.staff_pos % 2 == 0) ? (ng.staff_pos + 1) : ng.staff_pos;
            const float dot_y = y_for_staff_pos(mhit.y_bottom, sp, dot_pos);
            for (int dot = 0; dot < ev.duration.dots; ++dot)
            {
                const float dot_x = right_edge + (0.45f + static_cast<float>(dot) * 0.55f) * sp;
                emit_music_glyph(page, fonts, smufl::kAugmentationDot, dot_x, dot_y, em, opt.ink);
            }

            hit.notes.push_back(
                NoteHit{note_idx, ng.cx, ng.cy, ng.head_w * 0.65f, sp * 0.6f, ng.staff_pos, ev.notes[note_idx].pitch});
        }

        // Ledger lines above (pos >= 10) and below (pos <= -2) the 5-line staff
        const float ledger_thick = 0.16f * sp;
        const float lx0 = geom.x - geom.notes[0].head_w * 0.5f - 0.35f * sp;
        const float lx1 = right_edge + 0.35f * sp;
        for (int pos = -2; pos >= min_pos; pos -= 2)
        {
            const float ly = y_for_staff_pos(mhit.y_bottom, sp, pos);
            page.lines.push_back(LineCmd{lx0, ly, lx1, ly, ledger_thick, opt.ink});
        }
        for (int pos = 10; pos <= max_pos; pos += 2)
        {
            const float ly = y_for_staff_pos(mhit.y_bottom, sp, pos);
            page.lines.push_back(LineCmd{lx0, ly, lx1, ly, ledger_thick, opt.ink});
        }

        // Stems and unbeamed flags
        if (ev.duration.base != DurationBase::Whole)
        {
            if (!geom.beamed)
            {
                geom.stem_x = geom.stem_up ? (geom.x + nh_black_w * 0.5f - stem_w * 0.5f)
                                           : (geom.x - nh_black_w * 0.5f + stem_w * 0.5f);
                geom.stem_y_start = geom.stem_up ? geom.notes.front().cy : geom.notes.back().cy;
                const float base_tip = (geom.stem_up ? geom.notes.back().cy : geom.notes.front().cy) +
                                       (geom.stem_up ? -3.4f * sp : 3.4f * sp);
                const float mid_line_y = y_for_staff_pos(mhit.y_bottom, sp, 4);
                geom.stem_y_tip = geom.stem_up ? std::min(base_tip, mid_line_y) : std::max(base_tip, mid_line_y);
            }

            page.lines.push_back(
                LineCmd{geom.stem_x, geom.stem_y_start, geom.stem_x, geom.stem_y_tip, stem_w, opt.ink});

            if (!geom.beamed && ev.duration.beam_level() > 0)
            {
                const uint32_t flag_cp = flag_codepoint(ev.duration.base, geom.stem_up);
                if (flag_cp != 0)
                {
                    emit_music_glyph(page, fonts, flag_cp, geom.stem_x - stem_w * 0.5f, geom.stem_y_tip, em, opt.ink);
                }
            }
            min_y = std::min(min_y, std::min(geom.stem_y_start, geom.stem_y_tip));
            max_y = std::max(max_y, std::max(geom.stem_y_start, geom.stem_y_tip));
        }

        // Articulations (placed on the notehead side opposite the stem)
        if (ev.articulations != ArticNone)
        {
            const bool above = !geom.stem_up;
            float ay = above ? (std::min(mhit.y_top, geom.notes.back().cy) - 1.25f * sp)
                             : (std::max(mhit.y_bottom, geom.notes.front().cy) + 1.25f * sp);
            const float step_y = above ? -1.1f * sp : 1.1f * sp;
            if (ev.articulations & ArticStaccato)
            {
                emit_music_glyph_centered(page, fonts, above ? smufl::kArticStaccatoAbove : smufl::kArticStaccatoBelow,
                                          geom.x, ay, em, opt.ink);
                ay += step_y;
            }
            if (ev.articulations & ArticTenuto)
            {
                emit_music_glyph_centered(page, fonts, above ? smufl::kArticTenutoAbove : smufl::kArticTenutoBelow,
                                          geom.x, ay, em, opt.ink);
                ay += step_y;
            }
            if (ev.articulations & ArticAccent)
            {
                emit_music_glyph_centered(page, fonts, above ? smufl::kArticAccentAbove : smufl::kArticAccentBelow,
                                          geom.x, ay, em, opt.ink);
                ay += step_y;
            }
            if (!above)
            {
                max_y = std::max(max_y, ay);
            }
            if (ev.articulations & ArticFermata)
            {
                float fy = std::min(mhit.y_top, min_y) - 1.6f * sp;
                if (above)
                {
                    fy = std::min(fy, ay - 0.3f * sp); // clear of the articulations already above the note
                }
                emit_music_glyph_centered(page, fonts, smufl::kFermataAbove, geom.x, fy, em, opt.ink);
            }
        }

        staff_max_below_y = std::max(staff_max_below_y, max_y);

        // Dynamics below the staff
        if (ev.dynamic != Dynamic::None)
        {
            const float dyn_y = std::max(mhit.y_bottom, max_y) + 2.8f * sp;
            emit_music_glyph(page, fonts, dynamic_codepoint(ev.dynamic), geom.x - 0.8f * sp, dyn_y, em * 0.92f,
                             opt.ink);
            staff_max_below_y = std::max(staff_max_below_y, dyn_y + kDynamicDescentSp * sp);
        }

        // Collect lyrics for Pass 8 (uniform baseline + syllable hyphenation per system)
        if (!ev.lyric.empty())
        {
            const ParsedLyric parsed = parse_lyric_display(ev.lyric);
            const float text_w = fonts.text.measure_text(parsed.display, kLyricFontSizePt);
            staff_lyrics.push_back(PlacedLyricItem{geom.x, text_w, parsed.display, parsed.hyphen_after});
        }

        // Resolve incoming ties and record outgoing ties
        for (size_t note_idx = 0; note_idx < ev.notes.size(); ++note_idx)
        {
            const auto& note = ev.notes[note_idx];
            const auto& ng = geom.notes[note_idx];
            if (note.tie_end)
            {
                for (auto it = staff_ties.begin(); it != staff_ties.end(); ++it)
                {
                    if (it->pitch == note.pitch)
                    {
                        const float tx1 = ng.head_x - 0.15f * sp;
                        const float ty1 = ng.cy + (it->curve_up ? -0.45f * sp : 0.45f * sp);
                        if (it->system_idx == mhit.system_idx && it->page_idx == mhit.page_idx)
                        {
                            emit_slur_or_tie(page, it->x, it->y, tx1, ty1, it->curve_up, sp, opt.ink, true);
                        }
                        else
                        {
                            emit_slur_or_tie(page, mhit.content_x0 - 0.6f * sp, ty1, tx1, ty1, it->curve_up, sp,
                                             opt.ink, true);
                        }
                        staff_ties.erase(it);
                        break;
                    }
                }
            }
            if (note.tie_start)
            {
                const bool curve_up = !geom.stem_up;
                const float tx0 = ng.head_x + ng.head_w + 0.15f * sp;
                const float ty0 = ng.cy + (curve_up ? -0.45f * sp : 0.45f * sp);
                staff_ties.push_back(OpenTie{note.pitch, mhit.page_idx, mhit.system_idx, tx0, ty0, curve_up});
            }
        }

        // Slurs. The end comes first: a note can end one slur and start the next.
        const bool ends_slur = ev.slur_end && staff_slur.active;
        if (ends_slur)
        {
            const float sy1 =
                staff_slur.curve_up ? (geom.notes.back().cy - 1.0f * sp) : (geom.notes.front().cy + 1.0f * sp);
            emit_slur(layout, staff_slur, mhit, geom.x, sy1, opt.ink);
            staff_slur.active = false;
        }
        if (ev.slur_start && (ends_slur || !ev.slur_end)) // "(C4)" slurs a note to itself: nothing to draw
        {
            const bool curve_up = !geom.stem_up;
            const float sy = curve_up ? (geom.notes.back().cy - 1.0f * sp) : (geom.notes.front().cy + 1.0f * sp);
            staff_slur = OpenSlur{true, mhit.page_idx, mhit.system_idx, geom.x, sy, curve_up};
        }

        hit.y0 = std::min(mhit.y_top, min_y) - 0.8f * sp;
        hit.y1 = std::max(mhit.y_bottom, max_y) + 0.8f * sp;
        layout.events.push_back(std::move(hit));
    }
}

// ---- Pass 7: Tuplet brackets & centered ratio numerals ----

void emit_tuplet_brackets(PageDrawList& page, const Measure& measure, const std::vector<PlacedEventGeom>& geoms,
                          const FontBundle& fonts, const LayoutOptions& opt, float staff_top_y, float sp)
{
    size_t idx = 0;
    while (idx < measure.events.size())
    {
        if (!measure.events[idx].tuplet.active())
        {
            ++idx;
            continue;
        }
        const int tuplet_id = measure.events[idx].tuplet.group_id;
        const int actual = measure.events[idx].tuplet.actual;
        const int normal = measure.events[idx].tuplet.normal;
        size_t end_idx = idx;
        while (end_idx + 1 < measure.events.size() && measure.events[end_idx + 1].tuplet.group_id == tuplet_id)
        {
            ++end_idx;
        }

        float top_y = staff_top_y;
        for (size_t k = idx; k <= end_idx; ++k)
        {
            if (!measure.events[k].is_rest && !geoms[k].notes.empty())
            {
                top_y = std::min(top_y, std::min(geoms[k].notes.back().cy - 0.6f * sp, geoms[k].stem_y_tip));
            }
        }

        const float bracket_y = top_y - 2.1f * sp;
        const float bx0 = geoms[idx].x - 0.6f * sp;
        const float bx1 = geoms[end_idx].x + 0.6f * sp;
        const float bmid = 0.5f * (bx0 + bx1);
        const std::string label =
            (actual == 3 && normal == 2) ? "3" : (std::to_string(actual) + ":" + std::to_string(normal));

        emit_text(page, fonts, FontKind::Text, label, bmid, bracket_y + 0.35f * sp, 8.5f, opt.ink, 0.5f);

        if (end_idx > idx)
        {
            const float gap = (label.size() > 1 ? 1.8f : 0.9f) * sp;
            const float hook = 0.65f * sp;
            const float thickness = 0.14f * sp;
            if (bmid - gap > bx0)
            {
                page.lines.push_back(LineCmd{bx0, bracket_y + hook, bx0, bracket_y, thickness, opt.ink});
                page.lines.push_back(LineCmd{bx0, bracket_y, bmid - gap, bracket_y, thickness, opt.ink});
            }
            if (bx1 > bmid + gap)
            {
                page.lines.push_back(LineCmd{bmid + gap, bracket_y, bx1, bracket_y, thickness, opt.ink});
                page.lines.push_back(LineCmd{bx1, bracket_y, bx1, bracket_y + hook, thickness, opt.ink});
            }
        }
        idx = end_idx + 1;
    }
}

// ---- Pass 8: Uniform-baseline lyrics with centered syllable hyphens ----

void emit_system_lyrics(PageDrawList& page, const std::vector<PlacedLyricItem>& items, const FontBundle& fonts,
                        const LayoutOptions& opt, float reserved_baseline_y, float staff_max_below_y, float min_left_x,
                        float sp)
{
    if (items.empty())
    {
        return;
    }

    // Pass 2b reserved a baseline; only push lower if the real ink reached further than estimated.
    const float baseline_y =
        std::max(reserved_baseline_y, staff_max_below_y + (kLyricClearanceSp + kLyricAscentSp) * sp);
    const float hyphen_w = fonts.text.measure_text("-", kLyricFontSizePt);
    const float min_gap = 0.55f * sp;

    // Resolve left-edge and neighbor nudging so syllables never collide
    std::vector<float> draw_x(items.size());
    float prev_right = min_left_x;
    for (size_t i = 0; i < items.size(); ++i)
    {
        float cx = items[i].x_center;
        const float half_w = items[i].text_w * 0.5f;
        const float min_cx = prev_right + half_w;
        if (cx < min_cx)
        {
            cx = min_cx;
        }
        draw_x[i] = cx;
        prev_right = cx + half_w + min_gap + (items[i].hyphen_after ? (hyphen_w + 0.4f * sp) : 0.0f);
    }

    for (size_t i = 0; i < items.size(); ++i)
    {
        const auto& item = items[i];
        emit_text(page, fonts, FontKind::Text, item.display, draw_x[i], baseline_y, kLyricFontSizePt, opt.ink, 0.5f);

        if (item.hyphen_after)
        {
            const float cur_right = draw_x[i] + item.text_w * 0.5f;
            if (i + 1 < items.size())
            {
                const float next_left = draw_x[i + 1] - items[i + 1].text_w * 0.5f;
                const float gap = next_left - cur_right;
                const float hx =
                    (gap >= hyphen_w + 2.0f) ? (0.5f * (cur_right + next_left)) : (cur_right + hyphen_w * 0.5f + 1.0f);
                emit_text(page, fonts, FontKind::Text, "-", hx, baseline_y, kLyricFontSizePt, opt.ink, 0.5f);
            }
            else
            {
                // Word continues on the next system
                emit_text(page, fonts, FontKind::Text, "-", cur_right + hyphen_w * 0.5f + 1.5f, baseline_y,
                          kLyricFontSizePt, opt.ink, 0.5f);
            }
        }
    }
}

} // namespace

bool SheetLayout::playhead_at_beat(double beat, size_t& out_page, float& out_x, float& out_y0, float& out_y1) const
{
    if (systems.empty() || measures.empty())
    {
        return false;
    }

    const MeasureHit* chosen = nullptr;
    for (const auto& mh : measures)
    {
        if (mh.staff_idx != 0)
        {
            continue;
        }
        if (beat >= mh.beat_start - 1e-6 && beat <= mh.beat_end + 1e-6)
        {
            chosen = &mh;
            break;
        }
        if (beat > mh.beat_end)
        {
            chosen = &mh;
        }
    }
    if (!chosen)
    {
        chosen = &measures.front();
    }

    const SystemHit& sys = systems[std::min(chosen->system_idx, systems.size() - 1)];
    out_page = chosen->page_idx;
    out_y0 = sys.y_top - chosen->sp * 1.4f;
    out_y1 = sys.y_bottom + chosen->sp * 1.4f;

    std::vector<const EventHit*> staff_events;
    for (const auto& eh : events)
    {
        if (eh.staff_idx == 0 && eh.measure_idx == chosen->measure_idx)
        {
            staff_events.push_back(&eh);
        }
    }

    if (staff_events.empty())
    {
        const double dur = std::max(1e-4, chosen->beat_end - chosen->beat_start);
        const double t = std::clamp((beat - chosen->beat_start) / dur, 0.0, 1.0);
        out_x = chosen->content_x0 + static_cast<float>(t) * (chosen->content_x1 - chosen->content_x0);
        return true;
    }

    for (size_t i = 0; i < staff_events.size(); ++i)
    {
        const EventHit* ev = staff_events[i];
        if (beat >= ev->beat_start - 1e-6 && beat <= ev->beat_end + 1e-6)
        {
            const float next_x = (i + 1 < staff_events.size()) ? staff_events[i + 1]->x_center : chosen->x1;
            const double dur = std::max(1e-4, ev->beat_end - ev->beat_start);
            const double t = std::clamp((beat - ev->beat_start) / dur, 0.0, 1.0);
            out_x = ev->x_center + static_cast<float>(t) * (next_x - ev->x_center);
            return true;
        }
    }

    out_x = (beat < staff_events.front()->beat_start) ? staff_events.front()->x_center : chosen->x1;
    return true;
}

SheetLayout layout_score(const Score& raw_score, const FontBundle& fonts, const LayoutOptions& opt)
{
    Score score = raw_score;
    score.ensure_non_empty();

    SheetLayout result;
    const float page_w = (opt.paper == PaperSize::A4) ? 595.28f : 612.0f;
    const float page_h = (opt.paper == PaperSize::A4) ? 841.89f : 792.0f;
    const float sp = std::max(2.5f, opt.staff_space_pt);
    const float em = 4.0f * sp;
    const float content_w = std::max(120.0f, page_w - opt.margin_left - opt.margin_right);
    const size_t num_staves = score.staves.size();

    const MeasureColumnMetrics metrics = compute_measure_metrics(score, fonts, sp);
    result.total_beats = metrics.total_beats;

    const std::vector<SystemPlan> sys_plans = plan_systems(score, metrics, content_w, sp);

    const float staff_h = 4.0f * sp;
    auto new_page = [&]() -> PageDrawList&
    {
        result.pages.push_back(PageDrawList{page_w, page_h, opt.paper_bg, {}, {}, {}, {}});
        return result.pages.back();
    };

    new_page();
    float cursor_y = emit_page_header(result.pages[0], score, fonts, opt, page_w, opt.margin_top);

    std::vector<std::vector<OpenTie>> open_ties(num_staves);
    std::vector<OpenSlur> open_slurs(num_staves);
    float prev_below_sp = 0.0f; // ink below the previous system's last staff, in staff spaces

    const float nh_black_w =
        std::max(sp * 1.05f, fonts.music.advance_width(fonts.music.glyph_index(smufl::kNoteheadBlack), em));
    const float nh_whole_w =
        std::max(sp * 1.45f, fonts.music.advance_width(fonts.music.glyph_index(smufl::kNoteheadWhole), em));

    for (size_t sys_idx = 0; sys_idx < sys_plans.size(); ++sys_idx)
    {
        const auto& plan = sys_plans[sys_idx];

        const SystemVerticalPlan vplan = plan_system_vertical(score, plan, sp);
        const std::vector<StaffVerticalExtent>& extents = vplan.extents;
        const float above_first_sp = vplan.above_first_sp;
        const float system_h = vplan.height;
        const float below_last = extents.back().total_below_sp() * sp;

        // Distance from the previous system's bottom line (or the title block / page top) to our top line.
        float lead = 0.0f;
        if (sys_idx == 0)
        {
            lead = std::max(5.0f, above_first_sp + 2.0f) * sp;
        }
        else
        {
            lead = std::max(kMinSystemGapSp, prev_below_sp + above_first_sp + kSystemPaddingSp) * sp;
        }
        const bool first_on_page = cursor_y <= opt.margin_top + 40.0f;
        if (!first_on_page && cursor_y + lead + system_h + below_last > page_h - opt.margin_bottom)
        {
            new_page();
            cursor_y = opt.margin_top;
            lead = (above_first_sp + 2.0f) * sp;
        }

        const size_t page_idx = result.pages.size() - 1;
        PageDrawList& page = result.pages[page_idx];

        const float sys_x0 = opt.margin_left + (num_staves > 1 ? 1.8f * sp : 0.0f);
        const float sys_total_w =
            plan.header_width + std::accumulate(plan.column_widths.begin(), plan.column_widths.end(), 0.0f);
        const float sys_x1 = std::min(page_w - opt.margin_right, sys_x0 + sys_total_w);
        const float y_sys_top = cursor_y + lead;

        std::vector<float> staff_tops(num_staves);
        std::vector<float> staff_bots(num_staves);
        float staff_cursor_y = y_sys_top;
        for (size_t si = 0; si < num_staves; ++si)
        {
            staff_tops[si] = staff_cursor_y;
            staff_bots[si] = staff_cursor_y + staff_h;
            staff_cursor_y = staff_bots[si] + vplan.staff_gaps[si];
        }
        const float y_sys_bot = staff_bots.back();

        std::vector<std::vector<PlacedLyricItem>> sys_lyrics(num_staves);
        std::vector<float> staff_max_below(num_staves);
        for (size_t si = 0; si < num_staves; ++si)
        {
            staff_max_below[si] = staff_bots[si];
        }

        result.systems.push_back(SystemHit{
            page_idx,
            sys_idx,
            plan.measure_start,
            plan.measure_end,
            sys_x0,
            sys_x1,
            y_sys_top,
            y_sys_bot,
            metrics.beat_start[plan.measure_start],
            metrics.beat_start[plan.measure_end - 1] + metrics.beat_duration[plan.measure_end - 1],
        });

        emit_system_chrome(page, score, fonts, opt, plan, sys_idx, sys_x0, sys_x1, staff_tops, staff_bots, sp);

        float col_x = sys_x0 + plan.header_width;
        for (size_t local_idx = 0; local_idx < plan.column_widths.size(); ++local_idx)
        {
            const size_t measure_idx = plan.measure_start + local_idx;
            const float col_x1 =
                (local_idx + 1 == plan.column_widths.size()) ? sys_x1 : (col_x + plan.column_widths[local_idx]);

            if (score.staves[0].measures.size() > measure_idx)
            {
                const auto& top_measure = score.staves[0].measures[measure_idx];
                if (top_measure.start_barline == Barline::RepeatStart)
                {
                    emit_barline(page, Barline::RepeatStart, col_x, y_sys_top, y_sys_bot, sp, opt.ink, true,
                                 staff_bots);
                }
                if (top_measure.tempo_change.has_value())
                {
                    const float ty = y_sys_top - 2.6f * sp;
                    emit_music_glyph(page, fonts, smufl::kMetNoteQuarterUp, col_x + 0.4f * sp, ty, em * 0.65f, opt.ink);
                    emit_text(page, fonts, FontKind::Text, " = " + std::to_string(*top_measure.tempo_change),
                              col_x + 1.5f * sp, ty, 9.5f, opt.ink);
                }
            }

            for (size_t staff_idx = 0; staff_idx < num_staves; ++staff_idx)
            {
                const auto& staff = score.staves[staff_idx];
                const float y_top = staff_tops[staff_idx];
                const float y_bot = staff_bots[staff_idx];
                const Clef clef = score.effective_clef(staff_idx, measure_idx);
                const KeySignature key_sig = score.effective_key(staff_idx, measure_idx);
                const TimeSignature time_sig = score.effective_time(staff_idx, measure_idx);

                float content_x0 = col_x + 1.2f * sp;
                const float content_x1 = col_x1 - 1.2f * sp;

                if (measure_idx < staff.measures.size())
                {
                    const auto& measure = staff.measures[measure_idx];
                    if (measure.start_barline == Barline::RepeatStart)
                    {
                        content_x0 += 1.8f * sp;
                    }
                    if (measure_idx > 0 && measure.clef_change)
                    {
                        emit_music_glyph(page, fonts, clef_codepoint(*measure.clef_change), content_x0,
                                         y_for_staff_pos(y_bot, sp, clef_anchor_pos(*measure.clef_change)), em * 0.85f,
                                         opt.ink);
                        content_x0 += 3.0f * sp;
                    }
                    if (measure_idx > 0 && measure.key_change)
                    {
                        content_x0 =
                            emit_key_signature(page, fonts, *measure.key_change, clef, content_x0, y_bot, sp, opt.ink);
                    }
                    if (measure_idx > 0 && measure.time_change)
                    {
                        emit_time_signature(page, fonts, *measure.time_change, content_x0 + 1.1f * sp, y_bot, sp,
                                            opt.ink);
                        content_x0 += 2.8f * sp;
                    }
                }

                MeasureHit mhit{
                    page_idx,
                    sys_idx,
                    staff_idx,
                    measure_idx,
                    col_x,
                    col_x1,
                    content_x0,
                    std::max(content_x0 + 4.0f * sp, content_x1),
                    y_top,
                    y_bot,
                    sp,
                    metrics.beat_start[measure_idx],
                    metrics.beat_start[measure_idx] + metrics.beat_duration[measure_idx],
                    clef,
                    key_sig,
                };
                result.measures.push_back(mhit);

                if (measure_idx >= staff.measures.size())
                {
                    continue;
                }
                const auto& measure = staff.measures[measure_idx];
                if (measure.events.empty())
                {
                    const float rx = 0.5f * (mhit.content_x0 + mhit.content_x1) - 0.6f * sp;
                    emit_music_glyph(page, fonts, smufl::kRestWhole, rx, y_for_staff_pos(y_bot, sp, 6), em, opt.ink);
                    continue;
                }

                auto geoms =
                    place_measure_events(measure, mhit, clef, key_sig, time_sig, fonts, nh_black_w, nh_whole_w);
                layout_and_emit_beams(page, measure, geoms, time_sig, nh_black_w, sp, opt.ink);
                emit_measure_events(page, result, measure, geoms, mhit, fonts, opt, nh_black_w, open_ties[staff_idx],
                                    open_slurs[staff_idx], sys_lyrics[staff_idx], staff_max_below[staff_idx]);
                emit_tuplet_brackets(page, measure, geoms, fonts, opt, y_top, sp);
            }

            Barline end_barline = Barline::Normal;
            if (score.staves[0].measures.size() > measure_idx)
            {
                end_barline = score.staves[0].measures[measure_idx].end_barline;
            }
            emit_barline(page, end_barline, col_x1, y_sys_top, y_sys_bot, sp, opt.ink, true, staff_bots);
            col_x = col_x1;
        }

        // Emit continuation tie stubs when a tie crosses a system break
        for (size_t staff_idx = 0; staff_idx < num_staves; ++staff_idx)
        {
            for (const auto& tie : open_ties[staff_idx])
            {
                if (tie.system_idx == sys_idx && tie.page_idx == page_idx)
                {
                    emit_slur_or_tie(page, tie.x, tie.y, sys_x1 - 0.3f * sp, tie.y, tie.curve_up, sp, opt.ink, true);
                }
            }
        }

        // Emit lyrics per staff on a uniform baseline with centered hyphens
        for (size_t staff_idx = 0; staff_idx < num_staves; ++staff_idx)
        {
            const float reserved_baseline_y = staff_bots[staff_idx] + extents[staff_idx].lyric_baseline_sp * sp;
            emit_system_lyrics(page, sys_lyrics[staff_idx], fonts, opt, reserved_baseline_y, staff_max_below[staff_idx],
                               sys_x0 + plan.header_width, sp);
        }

        cursor_y = y_sys_bot;
        prev_below_sp = extents.back().total_below_sp();
    }

    if (opt.show_page_numbers && result.pages.size() > 1)
    {
        for (size_t pi = 0; pi < result.pages.size(); ++pi)
        {
            emit_text(result.pages[pi], fonts, FontKind::Text, std::to_string(pi + 1), page_w * 0.5f,
                      page_h - opt.margin_bottom * 0.45f, 9.5f, opt.muted, 0.5f);
        }
    }

    return result;
}

} // namespace takt
