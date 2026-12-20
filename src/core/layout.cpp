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

constexpr int kSharpStaffPos[4][7] = {
    {8, 5, 9, 6, 3, 7, 4}, // Treble
    {6, 3, 7, 4, 1, 5, 2}, // Bass
    {7, 4, 8, 5, 2, 6, 3}, // Alto
    {2, 6, 3, 7, 4, 8, 5}, // Tenor
};

constexpr int kFlatStaffPos[4][7] = {
    {4, 7, 3, 6, 2, 5, 1},  // Treble
    {2, 5, 1, 4, 0, 3, -1}, // Bass
    {3, 6, 2, 5, 1, 4, 0},  // Alto
    {5, 8, 4, 7, 3, 6, 2},  // Tenor
};

inline float y_for_pos(float y_bottom, float sp, int pos)
{
    return y_bottom - static_cast<float>(pos) * (0.5f * sp);
}

uint32_t clef_codepoint(Clef c)
{
    switch (c)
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

int clef_anchor_pos(Clef c)
{
    switch (c)
    {
    case Clef::Treble:
        return 2;
    case Clef::Bass:
        return 6;
    case Clef::Alto:
        return 4;
    case Clef::Tenor:
        return 6;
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

uint32_t dynamic_codepoint(Dynamic d)
{
    switch (d)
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
    const float total_w = face.measure_text(utf8, size_pt);
    float cursor = x - total_w * align;
    size_t i = 0;
    while (i < utf8.size())
    {
        const uint32_t cp = decode_utf8_next(utf8, i);
        const uint32_t gid = face.glyph_index(cp);
        if (gid != 0)
        {
            page.glyphs.push_back(GlyphCmd{kind, gid, cursor, y, size_pt, color});
        }
        cursor += face.advance_width(gid, size_pt);
    }
}

void emit_music_glyph(PageDrawList& page, const FontBundle& fonts, uint32_t cp, float x, float y, float size_pt,
                      ColorRGBA color)
{
    const uint32_t gid = fonts.music.glyph_index(cp);
    if (gid != 0)
    {
        page.glyphs.push_back(GlyphCmd{FontKind::Music, gid, x, y, size_pt, color});
    }
}

void emit_rect(PageDrawList& page, float x0, float y0, float x1, float y1, ColorRGBA color)
{
    QuadCmd q;
    q.x[0] = x0;
    q.y[0] = y0;
    q.x[1] = x1;
    q.y[1] = y0;
    q.x[2] = x1;
    q.y[2] = y1;
    q.x[3] = x0;
    q.y[3] = y1;
    q.color = color;
    page.quads.push_back(q);
}

void emit_barline(PageDrawList& page, Barline bl, float x, float y_top, float y_bot, float sp, ColorRGBA color,
                  bool draw_repeat_dots, const std::vector<float>& staff_bottoms)
{
    const float thin = 0.16f * sp;
    const float thick = 0.48f * sp;
    const float gap = 0.45f * sp;

    auto draw_dots = [&](float dx)
    {
        if (!draw_repeat_dots)
        {
            return;
        }
        const float r = 0.22f * sp;
        for (float sb : staff_bottoms)
        {
            const float y1 = y_for_pos(sb, sp, 3);
            const float y2 = y_for_pos(sb, sp, 5);
            emit_rect(page, dx - r, y1 - r, dx + r, y1 + r, color);
            emit_rect(page, dx - r, y2 - r, dx + r, y2 + r, color);
        }
    };

    switch (bl)
    {
    case Barline::Normal:
        page.lines.push_back(LineCmd{x, y_top, x, y_bot, thin, color});
        break;
    case Barline::Double:
        page.lines.push_back(LineCmd{x - gap, y_top, x - gap, y_bot, thin, color});
        page.lines.push_back(LineCmd{x, y_top, x, y_bot, thin, color});
        break;
    case Barline::Final:
        page.lines.push_back(LineCmd{x - thick - gap, y_top, x - thick - gap, y_bot, thin, color});
        emit_rect(page, x - thick, y_top, x, y_bot, color);
        break;
    case Barline::RepeatStart:
        emit_rect(page, x, y_top, x + thick, y_bot, color);
        page.lines.push_back(LineCmd{x + thick + gap, y_top, x + thick + gap, y_bot, thin, color});
        draw_dots(x + thick + gap + 0.7f * sp);
        break;
    case Barline::RepeatEnd:
        draw_dots(x - thick - gap - 0.7f * sp);
        page.lines.push_back(LineCmd{x - thick - gap, y_top, x - thick - gap, y_bot, thin, color});
        emit_rect(page, x - thick, y_top, x, y_bot, color);
        break;
    case Barline::RepeatBoth:
        draw_dots(x - thick - gap - 0.7f * sp);
        page.lines.push_back(LineCmd{x - thick - gap, y_top, x - thick - gap, y_bot, thin, color});
        emit_rect(page, x - thick * 0.5f, y_top, x + thick * 0.5f, y_bot, color);
        page.lines.push_back(LineCmd{x + thick + gap, y_top, x + thick + gap, y_bot, thin, color});
        draw_dots(x + thick + gap + 0.7f * sp);
        break;
    }
}

void emit_time_sig(PageDrawList& page, const FontBundle& fonts, const TimeSignature& ts, float x_center, float y_bot,
                   float sp, ColorRGBA color)
{
    const float em = 4.0f * sp;
    auto draw_num = [&](int val, int anchor_pos)
    {
        const std::string s = std::to_string(val);
        float total_w = 0.0f;
        for (char c : s)
        {
            const uint32_t gid = fonts.music.glyph_index(smufl::kTimeSig0 + static_cast<uint32_t>(c - '0'));
            total_w += fonts.music.advance_width(gid, em);
        }
        float cx = x_center - total_w * 0.5f;
        const float y = y_for_pos(y_bot, sp, anchor_pos);
        for (char c : s)
        {
            const uint32_t cp = smufl::kTimeSig0 + static_cast<uint32_t>(c - '0');
            const uint32_t gid = fonts.music.glyph_index(cp);
            if (gid != 0)
            {
                page.glyphs.push_back(GlyphCmd{FontKind::Music, gid, cx, y, em, color});
                cx += fonts.music.advance_width(gid, em);
            }
        }
    };
    draw_num(ts.num, 6);
    draw_num(ts.den, 2);
}

float key_sig_width(const KeySignature& ks, float sp)
{
    const int n = std::min(7, std::abs(ks.fifths));
    return (n > 0) ? (static_cast<float>(n) * 0.95f * sp + 0.6f * sp) : 0.0f;
}

float emit_key_sig(PageDrawList& page, const FontBundle& fonts, const KeySignature& ks, Clef clef, float x, float y_bot,
                   float sp, ColorRGBA color)
{
    const int n = std::min(7, std::abs(ks.fifths));
    if (n == 0)
    {
        return x;
    }
    const float em = 4.0f * sp;
    const int ci = static_cast<int>(clef);
    const uint32_t cp = (ks.fifths > 0) ? smufl::kAccSharp : smufl::kAccFlat;
    for (int i = 0; i < n; ++i)
    {
        const int pos = (ks.fifths > 0) ? kSharpStaffPos[ci][i] : kFlatStaffPos[ci][i];
        emit_music_glyph(page, fonts, cp, x, y_for_pos(y_bot, sp, pos), em, color);
        x += 0.95f * sp;
    }
    return x + 0.6f * sp;
}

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
    float x = 0.0f; // canonical notehead column center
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

float event_weight(const Event& ev)
{
    if (ev.is_whole_measure_rest)
    {
        return 3.2f;
    }
    const double beats = ev.effective_quarter_beats().to_double();
    // Logarithmic/sublinear engraving spacing: whole notes aren't 8x wider than eighths
    float w = static_cast<float>(std::pow(std::max(0.125, beats), 0.58)) * 2.6f;
    if (!ev.is_rest)
    {
        // Slight extra room for chords & accidentals
        if (ev.notes.size() > 1)
        {
            w += 0.35f;
        }
    }
    return std::max(1.15f, w);
}

void emit_slur_or_tie(PageDrawList& page, float x0, float y0, float x1, float y1, bool curve_up, float sp,
                      ColorRGBA color, bool is_tie)
{
    const float dx = std::max(1.0f, x1 - x0);
    const float lift = std::clamp(dx * (is_tie ? 0.18f : 0.22f), sp * 0.8f, sp * (is_tie ? 1.8f : 2.8f));
    const float dir = curve_up ? -1.0f : 1.0f;
    const float cx0 = x0 + dx * 0.28f;
    const float cx1 = x0 + dx * 0.72f;
    const float cy0 = y0 + (y1 - y0) * 0.28f + dir * lift;
    const float cy1 = y0 + (y1 - y0) * 0.72f + dir * lift;
    const float thick = (is_tie ? 0.22f : 0.24f) * sp;
    page.curves.push_back(BezierStrokeCmd{x0, y0, cx0, cy0, cx1, cy1, x1, y1, thick, color});
    // Slightly thickened center for classical tapered look
    page.curves.push_back(
        BezierStrokeCmd{x0, y0, cx0, cy0 + dir * 0.14f * sp, cx1, cy1 + dir * 0.14f * sp, x1, y1, thick * 0.8f, color});
}

// Determine beat group index for automatic beaming
int beam_group_index(double local_beat, const TimeSignature& ts)
{
    double group_beats = 1.0; // quarter note default
    if (ts.den == 8 && (ts.num % 3 == 0) && ts.num >= 6)
    {
        group_beats = 1.5; // compound meter: dotted quarter = 3 eighths
    }
    else if (ts.den == 2)
    {
        group_beats = 2.0; // cut time / alla breve
    }
    else if (ts.num == 4 && ts.den == 4)
    {
        group_beats = 2.0; // group up to half-measure (4 eighths) in 4/4, standard classical beaming
    }
    return static_cast<int>(std::floor((local_beat + 1e-4) / group_beats));
}

} // namespace

bool SheetLayout::playhead_at_beat(double beat, size_t& out_page, float& out_x, float& out_y0, float& out_y1) const
{
    if (systems.empty() || measures.empty())
    {
        return false;
    }

    // Prefer staff 0 measures for playhead interpolation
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

    // Interpolate accurately between events inside this measure
    std::vector<const EventHit*> evs;
    for (const auto& eh : events)
    {
        if (eh.staff_idx == 0 && eh.measure_idx == chosen->measure_idx)
        {
            evs.push_back(&eh);
        }
    }

    if (evs.empty())
    {
        const double dur = std::max(1e-4, chosen->beat_end - chosen->beat_start);
        const double t = std::clamp((beat - chosen->beat_start) / dur, 0.0, 1.0);
        out_x = chosen->content_x0 + static_cast<float>(t) * (chosen->content_x1 - chosen->content_x0);
        return true;
    }

    for (size_t i = 0; i < evs.size(); ++i)
    {
        const EventHit* e = evs[i];
        if (beat >= e->beat_start - 1e-6 && beat <= e->beat_end + 1e-6)
        {
            const float next_x = (i + 1 < evs.size()) ? evs[i + 1]->x_center : chosen->x1;
            const double dur = std::max(1e-4, e->beat_end - e->beat_start);
            const double t = std::clamp((beat - e->beat_start) / dur, 0.0, 1.0);
            out_x = e->x_center + static_cast<float>(t) * (next_x - e->x_center);
            return true;
        }
    }

    if (beat < evs.front()->beat_start)
    {
        out_x = evs.front()->x_center;
    }
    else
    {
        out_x = chosen->x1;
    }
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
    const size_t num_measures = static_cast<size_t>(score.measure_count());

    // 1. Precompute global beat timeline & natural width per measure column
    std::vector<double> measure_beat_start(num_measures, 0.0);
    std::vector<double> measure_beat_dur(num_measures, 4.0);
    std::vector<float> measure_min_w(num_measures, 0.0f);

    double running_beat = 0.0;
    for (size_t mi = 0; mi < num_measures; ++mi)
    {
        measure_beat_start[mi] = running_beat;
        double max_m_beats = 0.0;
        float max_w = 10.0f * sp;

        for (size_t si = 0; si < num_staves; ++si)
        {
            const auto& st = score.staves[si];
            const TimeSignature ts = score.effective_time(si, mi);
            double m_beats = 0.0;
            float w = 2.6f * sp; // left + right padding

            if (mi < st.measures.size())
            {
                const auto& m = st.measures[mi];
                if (m.clef_change && mi > 0)
                {
                    w += 3.2f * sp;
                }
                if (m.key_change && mi > 0)
                {
                    w += key_sig_width(*m.key_change, sp) + 0.8f * sp;
                }
                if (m.time_change && mi > 0)
                {
                    w += 3.0f * sp;
                }
                if (m.events.empty())
                {
                    w += 8.0f * sp;
                    m_beats = ts.measure_quarter_beats().to_double();
                }
                else
                {
                    for (const auto& ev : m.events)
                    {
                        if (ev.is_whole_measure_rest)
                        {
                            m_beats += ts.measure_quarter_beats().to_double();
                        }
                        else
                        {
                            m_beats += ev.effective_quarter_beats().to_double();
                        }
                        w += event_weight(ev) * 1.95f * sp;
                    }
                }
            }
            else
            {
                m_beats = ts.measure_quarter_beats().to_double();
            }

            if (m_beats <= 1e-4)
            {
                m_beats = ts.measure_quarter_beats().to_double();
            }
            max_m_beats = std::max(max_m_beats, m_beats);
            max_w = std::max(max_w, w);
        }

        measure_beat_dur[mi] = max_m_beats;
        measure_min_w[mi] = max_w;
        running_beat += max_m_beats;
    }
    result.total_beats = running_beat;

    // 2. Pack measures into systems
    struct SystemPlan
    {
        size_t m_start = 0;
        size_t m_end = 0;
        float header_w = 0.0f;
        std::vector<float> col_widths;
    };
    std::vector<SystemPlan> sys_plans;

    size_t cur_m = 0;
    while (cur_m < num_measures)
    {
        const bool first_sys = sys_plans.empty();
        float max_ks_w = 0.0f;
        for (size_t si = 0; si < num_staves; ++si)
        {
            max_ks_w = std::max(max_ks_w, key_sig_width(score.effective_key(si, cur_m), sp));
        }
        const float clef_w = 4.0f * sp;
        const float time_w = first_sys ? 3.4f * sp : 0.0f;
        const float header_w = 1.0f * sp + clef_w + max_ks_w + time_w + 1.2f * sp;
        const float avail = std::max(60.0f, content_w - header_w);

        size_t end_m = cur_m;
        float sum_w = 0.0f;
        while (end_m < num_measures)
        {
            const float mw = measure_min_w[end_m];
            if (end_m > cur_m && sum_w + mw > avail)
            {
                break;
            }
            sum_w += mw;
            ++end_m;
        }
        if (end_m == cur_m)
        {
            end_m = cur_m + 1;
            sum_w = measure_min_w[cur_m];
        }

        SystemPlan sp_plan;
        sp_plan.m_start = cur_m;
        sp_plan.m_end = end_m;
        sp_plan.header_w = header_w;

        const bool is_last_system = (end_m == num_measures);
        const bool justify = (!is_last_system) || (sum_w >= avail * 0.58f) || (sys_plans.empty());
        const float target_w = justify ? avail : std::min(avail, sum_w * 1.15f);
        const float scale = (sum_w > 1e-3f) ? (target_w / sum_w) : 1.0f;

        for (size_t m = cur_m; m < end_m; ++m)
        {
            sp_plan.col_widths.push_back(measure_min_w[m] * scale);
        }
        sys_plans.push_back(std::move(sp_plan));
        cur_m = end_m;
    }

    // 3. Paginate and engrave each system
    const float staff_h = 4.0f * sp;
    const float staff_gap = 9.5f * sp;   // vertical distance between staves in a grand staff/system
    const float system_gap = 12.0f * sp; // vertical distance between systems
    const float system_h =
        static_cast<float>(num_staves) * staff_h + static_cast<float>(num_staves > 1 ? num_staves - 1 : 0) * staff_gap;

    auto new_page = [&]() -> PageDrawList&
    {
        PageDrawList p;
        p.width_pt = page_w;
        p.height_pt = page_h;
        p.bg = opt.paper_bg;
        result.pages.push_back(std::move(p));
        return result.pages.back();
    };

    new_page();
    float cursor_y = opt.margin_top;

    // Header on page 1
    {
        PageDrawList& p0 = result.pages[0];
        if (!score.title.empty())
        {
            emit_text(p0, fonts, FontKind::Text, score.title, page_w * 0.5f, cursor_y + 18.0f, 20.0f, opt.ink, 0.5f);
            cursor_y += 24.0f;
        }
        if (!score.subtitle.empty())
        {
            emit_text(p0, fonts, FontKind::Text, score.subtitle, page_w * 0.5f, cursor_y + 11.0f, 11.5f, opt.muted,
                      0.5f);
            cursor_y += 16.0f;
        }
        if (!score.composer.empty())
        {
            emit_text(p0, fonts, FontKind::Text, score.composer, page_w - opt.margin_right, cursor_y + 10.0f, 11.0f,
                      opt.ink, 1.0f);
            cursor_y += 16.0f;
        }
        cursor_y += 18.0f;
    }

    // Persistent tie/slur tracking across measures/systems per staff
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
    std::vector<std::vector<OpenTie>> open_ties(num_staves);
    std::vector<OpenSlur> open_slurs(num_staves);

    const uint32_t nh_black_gid = fonts.music.glyph_index(smufl::kNoteheadBlack);
    const uint32_t nh_whole_gid = fonts.music.glyph_index(smufl::kNoteheadWhole);
    const float nh_black_w = std::max(sp * 1.05f, fonts.music.advance_width(nh_black_gid, em));
    const float nh_whole_w = std::max(sp * 1.45f, fonts.music.advance_width(nh_whole_gid, em));

    for (size_t sys_idx = 0; sys_idx < sys_plans.size(); ++sys_idx)
    {
        const auto& plan = sys_plans[sys_idx];
        const float top_pad = (sys_idx == 0) ? (5.0f * sp) : (3.5f * sp);

        if (cursor_y + top_pad + system_h + 3.0f * sp > page_h - opt.margin_bottom && cursor_y > opt.margin_top + 40.0f)
        {
            new_page();
            cursor_y = opt.margin_top + 12.0f;
        }

        const size_t page_idx = result.pages.size() - 1;
        PageDrawList& page = result.pages[page_idx];

        const float sys_x0 = opt.margin_left + (num_staves > 1 ? 1.8f * sp : 0.0f);
        const float sys_total_w = plan.header_w + std::accumulate(plan.col_widths.begin(), plan.col_widths.end(), 0.0f);
        const float sys_x1 = std::min(page_w - opt.margin_right, sys_x0 + sys_total_w);
        const float y_sys_top = cursor_y + top_pad;

        std::vector<float> staff_tops(num_staves);
        std::vector<float> staff_bots(num_staves);
        for (size_t si = 0; si < num_staves; ++si)
        {
            staff_tops[si] = y_sys_top + static_cast<float>(si) * (staff_h + staff_gap);
            staff_bots[si] = staff_tops[si] + staff_h;
        }
        const float y_sys_bot = staff_bots.back();

        SystemHit sys_hit;
        sys_hit.page_idx = page_idx;
        sys_hit.system_idx = sys_idx;
        sys_hit.measure_start = plan.m_start;
        sys_hit.measure_end = plan.m_end;
        sys_hit.x0 = sys_x0;
        sys_hit.x1 = sys_x1;
        sys_hit.y_top = y_sys_top;
        sys_hit.y_bottom = y_sys_bot;
        sys_hit.beat_start = measure_beat_start[plan.m_start];
        sys_hit.beat_end = measure_beat_start[plan.m_end - 1] + measure_beat_dur[plan.m_end - 1];
        result.systems.push_back(sys_hit);

        // Draw 5 staff lines for every staff
        const float staff_line_thick = 0.13f * sp;
        for (size_t si = 0; si < num_staves; ++si)
        {
            for (int l = 0; l < 5; ++l)
            {
                const float ly = staff_bots[si] - static_cast<float>(l) * sp;
                page.lines.push_back(LineCmd{sys_x0, ly, sys_x1, ly, staff_line_thick, opt.ink});
            }
        }

        // System left barline & grand staff brace
        page.lines.push_back(LineCmd{sys_x0, y_sys_top, sys_x0, y_sys_bot, 0.2f * sp, opt.ink});
        if (num_staves > 1)
        {
            // Draw crisp brace / bracket connecting staves
            const float bx = sys_x0 - 0.55f * sp;
            const float mid_y = 0.5f * (y_sys_top + y_sys_bot);
            const float brace_w = 1.15f * sp;
            // Upper curve of piano brace
            page.curves.push_back(BezierStrokeCmd{
                bx, y_sys_top, bx - brace_w * 1.1f, y_sys_top + (mid_y - y_sys_top) * 0.25f, bx + brace_w * 0.35f,
                mid_y - (mid_y - y_sys_top) * 0.2f, bx - brace_w, mid_y, 0.24f * sp, opt.ink});
            // Lower curve of piano brace
            page.curves.push_back(BezierStrokeCmd{
                bx - brace_w, mid_y, bx + brace_w * 0.35f, mid_y + (y_sys_bot - mid_y) * 0.2f, bx - brace_w * 1.1f,
                y_sys_bot - (y_sys_bot - mid_y) * 0.25f, bx, y_sys_bot, 0.24f * sp, opt.ink});
        }

        // Tempo marking above first measure of the piece
        if (sys_idx == 0)
        {
            const float tempo_y = y_sys_top - 2.6f * sp;
            emit_music_glyph(page, fonts, smufl::kMetNoteQuarterUp, sys_x0 + plan.header_w * 0.5f, tempo_y, em * 0.65f,
                             opt.ink);
            emit_text(page, fonts, FontKind::Text, " = " + std::to_string(score.tempo_bpm),
                      sys_x0 + plan.header_w * 0.5f + 1.1f * sp, tempo_y, 9.5f, opt.ink);
        }

        // Measure number at start of system (for systems after the first, or all if enabled)
        if (opt.show_measure_numbers && sys_idx > 0)
        {
            emit_text(page, fonts, FontKind::Sans, std::to_string(plan.m_start + 1), sys_x0, y_sys_top - 1.4f * sp,
                      8.0f, opt.muted);
        }

        // System header: Clef, Key Signature, and (on first system) Time Signature
        for (size_t si = 0; si < num_staves; ++si)
        {
            const Clef clef = score.effective_clef(si, plan.m_start);
            const KeySignature ks = score.effective_key(si, plan.m_start);
            const TimeSignature ts = score.effective_time(si, plan.m_start);

            float hx = sys_x0 + 0.8f * sp;
            emit_music_glyph(page, fonts, clef_codepoint(clef), hx,
                             y_for_pos(staff_bots[si], sp, clef_anchor_pos(clef)), em, opt.ink);
            hx += 4.0f * sp;
            hx = emit_key_sig(page, fonts, ks, clef, hx, staff_bots[si], sp, opt.ink);

            if (sys_idx == 0)
            {
                emit_time_sig(page, fonts, ts, hx + 1.55f * sp, staff_bots[si], sp, opt.ink);
            }
        }

        // Engrave each measure column in this system
        float col_x = sys_x0 + plan.header_w;
        for (size_t local_mi = 0; local_mi < plan.col_widths.size(); ++local_mi)
        {
            const size_t mi = plan.m_start + local_mi;
            const float col_w = plan.col_widths[local_mi];
            const float col_x1 = (local_mi + 1 == plan.col_widths.size()) ? sys_x1 : (col_x + col_w);

            // Start barline if repeat-start
            if (score.staves[0].measures.size() > mi &&
                score.staves[0].measures[mi].start_barline == Barline::RepeatStart)
            {
                emit_barline(page, Barline::RepeatStart, col_x, y_sys_top, y_sys_bot, sp, opt.ink, true, staff_bots);
            }

            // Inline tempo marking
            if (score.staves[0].measures.size() > mi && score.staves[0].measures[mi].tempo_change.has_value())
            {
                const int bpm = *score.staves[0].measures[mi].tempo_change;
                const float ty = y_sys_top - 2.6f * sp;
                emit_music_glyph(page, fonts, smufl::kMetNoteQuarterUp, col_x + 0.4f * sp, ty, em * 0.65f, opt.ink);
                emit_text(page, fonts, FontKind::Text, " = " + std::to_string(bpm), col_x + 1.5f * sp, ty, 9.5f,
                          opt.ink);
            }

            // Engrave each staff for measure mi
            for (size_t si = 0; si < num_staves; ++si)
            {
                const auto& st = score.staves[si];
                const float y_bot = staff_bots[si];
                const float y_top = staff_tops[si];
                const Clef clef = score.effective_clef(si, mi);
                const KeySignature ks = score.effective_key(si, mi);
                const TimeSignature ts = score.effective_time(si, mi);

                float content_x0 = col_x + 1.2f * sp;
                const float content_x1 = col_x1 - 1.2f * sp;

                if (mi < st.measures.size())
                {
                    const auto& m = st.measures[mi];
                    if (m.start_barline == Barline::RepeatStart)
                    {
                        content_x0 += 1.8f * sp;
                    }
                    if (mi > 0 && m.clef_change)
                    {
                        emit_music_glyph(page, fonts, clef_codepoint(*m.clef_change), content_x0,
                                         y_for_pos(y_bot, sp, clef_anchor_pos(*m.clef_change)), em * 0.85f, opt.ink);
                        content_x0 += 3.0f * sp;
                    }
                    if (mi > 0 && m.key_change)
                    {
                        content_x0 = emit_key_sig(page, fonts, *m.key_change, clef, content_x0, y_bot, sp, opt.ink);
                    }
                    if (mi > 0 && m.time_change)
                    {
                        emit_time_sig(page, fonts, *m.time_change, content_x0 + 1.1f * sp, y_bot, sp, opt.ink);
                        content_x0 += 2.8f * sp;
                    }
                }

                MeasureHit mhit;
                mhit.page_idx = page_idx;
                mhit.system_idx = sys_idx;
                mhit.staff_idx = si;
                mhit.measure_idx = mi;
                mhit.x0 = col_x;
                mhit.x1 = col_x1;
                mhit.content_x0 = content_x0;
                mhit.content_x1 = std::max(content_x0 + 4.0f * sp, content_x1);
                mhit.y_top = y_top;
                mhit.y_bottom = y_bot;
                mhit.sp = sp;
                mhit.beat_start = measure_beat_start[mi];
                mhit.beat_end = measure_beat_start[mi] + measure_beat_dur[mi];
                mhit.clef = clef;
                mhit.key = ks;
                result.measures.push_back(mhit);

                if (mi >= st.measures.size())
                {
                    continue;
                }
                const auto& m = st.measures[mi];
                if (m.events.empty())
                {
                    // Draw centered whole-measure rest
                    const float rx = 0.5f * (mhit.content_x0 + mhit.content_x1) - 0.6f * sp;
                    emit_music_glyph(page, fonts, smufl::kRestWhole, rx, y_for_pos(y_bot, sp, 6), em, opt.ink);
                    continue;
                }

                // Track measure-scoped accidentals by diatonic pitch (step + octave)
                std::map<int, int> bar_acc;

                // Horizontal spacing of events inside measure
                std::vector<float> weights(m.events.size());
                float total_wt = 0.0f;
                for (size_t ei = 0; ei < m.events.size(); ++ei)
                {
                    weights[ei] = event_weight(m.events[ei]);
                    total_wt += weights[ei];
                }
                const float avail_w = std::max(sp * 4.0f, mhit.content_x1 - mhit.content_x0);

                std::vector<PlacedEventGeom> geoms(m.events.size());
                float acc_w = 0.0f;
                double local_beat = 0.0;

                for (size_t ei = 0; ei < m.events.size(); ++ei)
                {
                    const auto& ev = m.events[ei];
                    auto& g = geoms[ei];
                    g.event_idx = ei;
                    g.local_beat = local_beat;
                    g.beat_start = measure_beat_start[mi] + local_beat;
                    const double ev_beats = ev.is_whole_measure_rest ? ts.measure_quarter_beats().to_double()
                                                                     : ev.effective_quarter_beats().to_double();
                    g.beat_end = g.beat_start + ev_beats;
                    local_beat += ev_beats;

                    if (m.events.size() == 1 && ev.is_whole_measure_rest)
                    {
                        g.x = 0.5f * (mhit.content_x0 + mhit.content_x1);
                    }
                    else
                    {
                        g.x = mhit.content_x0 + (acc_w + weights[ei] * 0.32f) / std::max(0.01f, total_wt) * avail_w;
                    }
                    acc_w += weights[ei];

                    if (!ev.is_rest && !ev.notes.empty())
                    {
                        // Stem direction: compare furthest note from middle line (pos = 4)
                        int min_pos = 999;
                        int max_pos = -999;
                        for (const auto& n : ev.notes)
                        {
                            const int p = Score::pitch_to_staff_pos(n.pitch, clef);
                            min_pos = std::min(min_pos, p);
                            max_pos = std::max(max_pos, p);
                        }
                        const int dist_above = max_pos - 4;
                        const int dist_below = 4 - min_pos;
                        g.stem_up = (dist_below > dist_above);

                        const float head_w = (ev.duration.base == DurationBase::Whole) ? nh_whole_w : nh_black_w;
                        const float stem_w = 0.14f * sp;

                        g.notes.resize(ev.notes.size());
                        for (size_t ni = 0; ni < ev.notes.size(); ++ni)
                        {
                            auto& ng = g.notes[ni];
                            ng.note_idx = ni;
                            ng.staff_pos = Score::pitch_to_staff_pos(ev.notes[ni].pitch, clef);
                            ng.head_w = head_w;
                            ng.cy = y_for_pos(y_bot, sp, ng.staff_pos);
                            ng.cx = g.x;
                            ng.head_x = g.x - head_w * 0.5f;

                            // Check accidental visibility
                            const int dia = ev.notes[ni].pitch.diatonic_index();
                            const int expected_alt =
                                bar_acc.count(dia) ? bar_acc[dia] : ks.default_alter(ev.notes[ni].pitch.step);
                            if (ev.notes[ni].pitch.alter != expected_alt || ev.notes[ni].pitch.force_accidental)
                            {
                                ng.show_accidental = true;
                                ng.acc_alter = ev.notes[ni].pitch.alter;
                                bar_acc[dia] = ev.notes[ni].pitch.alter;
                            }
                        }

                        // Resolve adjacent seconds in chords
                        if (g.notes.size() > 1)
                        {
                            if (g.stem_up)
                            {
                                for (size_t ni = 1; ni < g.notes.size(); ++ni)
                                {
                                    if (!g.notes[ni - 1].offset_side &&
                                        g.notes[ni].staff_pos - g.notes[ni - 1].staff_pos == 1)
                                    {
                                        g.notes[ni].offset_side = true;
                                        g.notes[ni].cx += head_w - stem_w;
                                        g.notes[ni].head_x += head_w - stem_w;
                                    }
                                }
                            }
                            else
                            {
                                for (size_t ni = g.notes.size() - 1; ni > 0; --ni)
                                {
                                    if (!g.notes[ni].offset_side &&
                                        g.notes[ni].staff_pos - g.notes[ni - 1].staff_pos == 1)
                                    {
                                        g.notes[ni - 1].offset_side = true;
                                        g.notes[ni - 1].cx -= head_w - stem_w;
                                        g.notes[ni - 1].head_x -= head_w - stem_w;
                                    }
                                }
                            }
                        }

                        // Stagger accidentals horizontally if vertically close
                        float base_acc_x = g.x - head_w * 0.5f - 1.15f * sp;
                        for (const auto& ng : g.notes)
                        {
                            if (ng.offset_side && !g.stem_up)
                            {
                                base_acc_x = std::min(base_acc_x, ng.head_x - 1.15f * sp);
                            }
                        }
                        std::vector<std::pair<int, float>> placed_accs;
                        for (int ni = static_cast<int>(g.notes.size()) - 1; ni >= 0; --ni)
                        {
                            auto& ng = g.notes[static_cast<size_t>(ni)];
                            if (!ng.show_accidental)
                            {
                                continue;
                            }
                            float ax = base_acc_x;
                            bool collided = true;
                            while (collided)
                            {
                                collided = false;
                                for (const auto& pa : placed_accs)
                                {
                                    if (std::abs(pa.first - ng.staff_pos) < 5 && std::abs(pa.second - ax) < 0.95f * sp)
                                    {
                                        ax -= 1.05f * sp;
                                        collided = true;
                                        break;
                                    }
                                }
                            }
                            ng.acc_x = ax;
                            placed_accs.push_back({ng.staff_pos, ax});
                        }
                    }
                }

                // Identify automatic beam groups
                struct BeamGroup
                {
                    size_t start = 0;
                    size_t end = 0; // inclusive
                };
                std::vector<BeamGroup> beam_groups;
                {
                    size_t i = 0;
                    while (i < m.events.size())
                    {
                        const auto& ev = m.events[i];
                        if (ev.is_rest || ev.duration.beam_level() == 0)
                        {
                            ++i;
                            continue;
                        }
                        const int grp = beam_group_index(geoms[i].local_beat, ts);
                        const int tup = ev.tuplet.group_id;
                        size_t j = i;
                        while (j + 1 < m.events.size())
                        {
                            const auto& nx = m.events[j + 1];
                            if (nx.is_rest || nx.duration.beam_level() == 0)
                            {
                                break;
                            }
                            if (tup != nx.tuplet.group_id)
                            {
                                break;
                            }
                            if (tup == 0 && beam_group_index(geoms[j + 1].local_beat, ts) != grp)
                            {
                                break;
                            }
                            ++j;
                        }
                        if (j > i)
                        {
                            beam_groups.push_back({i, j});
                            for (size_t k = i; k <= j; ++k)
                            {
                                geoms[k].beamed = true;
                            }
                        }
                        i = j + 1;
                    }
                }

                // Compute unified stem directions & beam lines for beam groups
                const float stem_w = 0.14f * sp;
                for (const auto& bg : beam_groups)
                {
                    int min_pos = 999;
                    int max_pos = -999;
                    int max_lvl = 1;
                    for (size_t k = bg.start; k <= bg.end; ++k)
                    {
                        max_lvl = std::max(max_lvl, m.events[k].duration.beam_level());
                        for (const auto& ng : geoms[k].notes)
                        {
                            min_pos = std::min(min_pos, ng.staff_pos);
                            max_pos = std::max(max_pos, ng.staff_pos);
                        }
                    }
                    const bool up = ((4 - min_pos) > (max_pos - 4));
                    for (size_t k = bg.start; k <= bg.end; ++k)
                    {
                        geoms[k].stem_up = up;
                        const float head_w = nh_black_w;
                        geoms[k].stem_x = up ? (geoms[k].x + head_w * 0.5f - stem_w * 0.5f)
                                             : (geoms[k].x - head_w * 0.5f + stem_w * 0.5f);
                    }

                    const float x0 = geoms[bg.start].stem_x;
                    const float x1 = geoms[bg.end].stem_x;
                    const float min_stem = (3.1f + 0.55f * static_cast<float>(max_lvl - 1)) * sp;

                    // Desired endpoint Y values from outer noteheads
                    const auto& n_start = up ? geoms[bg.start].notes.back() : geoms[bg.start].notes.front();
                    const auto& n_end = up ? geoms[bg.end].notes.back() : geoms[bg.end].notes.front();
                    float y0 = n_start.cy + (up ? -min_stem : min_stem);
                    float y1 = n_end.cy + (up ? -min_stem : min_stem);

                    // Clamp slope for clean engraving
                    const float dx = std::max(1.0f, x1 - x0);
                    float slope = std::clamp((y1 - y0) / dx, -0.22f, 0.22f);
                    const float mid_y = 0.5f * (y0 + y1);
                    y0 = mid_y - slope * dx * 0.5f;
                    y1 = mid_y + slope * dx * 0.5f;

                    // Shift beam away if any interior note gets too short a stem
                    for (size_t k = bg.start; k <= bg.end; ++k)
                    {
                        const float t = (geoms[k].stem_x - x0) / dx;
                        const float by = y0 + t * (y1 - y0);
                        const float ref_y = up ? geoms[k].notes.back().cy : geoms[k].notes.front().cy;
                        if (up)
                        {
                            const float need = ref_y - min_stem * 0.88f;
                            if (by > need)
                            {
                                const float delta = by - need;
                                y0 -= delta;
                                y1 -= delta;
                            }
                        }
                        else
                        {
                            const float need = ref_y + min_stem * 0.88f;
                            if (by < need)
                            {
                                const float delta = need - by;
                                y0 += delta;
                                y1 += delta;
                            }
                        }
                    }

                    // Assign stems to each event in group
                    for (size_t k = bg.start; k <= bg.end; ++k)
                    {
                        const float t = (geoms[k].stem_x - x0) / dx;
                        const float by = y0 + t * (y1 - y0);
                        geoms[k].stem_y_start = up ? geoms[k].notes.front().cy : geoms[k].notes.back().cy;
                        geoms[k].stem_y_tip = by;
                    }

                    // Emit beam quads for each level (1=8th, 2=16th, 3=32nd)
                    const float beam_thick = 0.48f * sp;
                    const float beam_step = 0.72f * sp;
                    const float dir_in = up ? 1.0f : -1.0f;

                    auto emit_beam_seg = [&](float bx0, float bx1, int level)
                    {
                        const float t0 = (bx0 - x0) / dx;
                        const float t1 = (bx1 - x0) / dx;
                        const float off = dir_in * static_cast<float>(level - 1) * beam_step;
                        const float by0 = y0 + t0 * (y1 - y0) + off;
                        const float by1 = y0 + t1 * (y1 - y0) + off;
                        const float d = dir_in * beam_thick;
                        QuadCmd q;
                        q.x[0] = bx0;
                        q.y[0] = by0;
                        q.x[1] = bx1;
                        q.y[1] = by1;
                        q.x[2] = bx1;
                        q.y[2] = by1 + d;
                        q.x[3] = bx0;
                        q.y[3] = by0 + d;
                        q.color = opt.ink;
                        page.quads.push_back(q);
                    };

                    for (int lvl = 1; lvl <= max_lvl; ++lvl)
                    {
                        size_t k = bg.start;
                        while (k <= bg.end)
                        {
                            if (m.events[k].duration.beam_level() < lvl)
                            {
                                ++k;
                                continue;
                            }
                            size_t run_end = k;
                            while (run_end + 1 <= bg.end && m.events[run_end + 1].duration.beam_level() >= lvl)
                            {
                                ++run_end;
                            }
                            if (run_end > k)
                            {
                                emit_beam_seg(geoms[k].stem_x - stem_w * 0.5f, geoms[run_end].stem_x + stem_w * 0.5f,
                                              lvl);
                            }
                            else
                            {
                                // Fractional beamlet
                                const float stub = 1.25f * sp;
                                if (k == bg.start)
                                {
                                    emit_beam_seg(geoms[k].stem_x, geoms[k].stem_x + stub, lvl);
                                }
                                else
                                {
                                    emit_beam_seg(geoms[k].stem_x - stub, geoms[k].stem_x, lvl);
                                }
                            }
                            k = run_end + 1;
                        }
                    }
                }

                // Render individual events (rests, noteheads, ledger lines, stems, flags, dots, articulations, ties,
                // slurs)
                for (size_t ei = 0; ei < m.events.size(); ++ei)
                {
                    const auto& ev = m.events[ei];
                    auto& g = geoms[ei];

                    EventHit ehit;
                    ehit.page_idx = page_idx;
                    ehit.system_idx = sys_idx;
                    ehit.staff_idx = si;
                    ehit.measure_idx = mi;
                    ehit.event_idx = ei;
                    ehit.x_center = g.x;
                    ehit.x0 = g.x - 1.2f * sp;
                    ehit.x1 = g.x + 1.2f * sp;
                    ehit.y0 = y_top;
                    ehit.y1 = y_bot;
                    ehit.beat_start = g.beat_start;
                    ehit.beat_end = g.beat_end;
                    ehit.is_rest = ev.is_rest;

                    if (ev.is_rest)
                    {
                        const DurationBase rb = ev.is_whole_measure_rest ? DurationBase::Whole : ev.duration.base;
                        const uint32_t rcp = rest_codepoint(rb);
                        const int rpos = (rb == DurationBase::Whole) ? 6 : 4;
                        const float ry = y_for_pos(y_bot, sp, rpos);
                        const float rw = fonts.music.advance_width(fonts.music.glyph_index(rcp), em);
                        emit_music_glyph(page, fonts, rcp, g.x - rw * 0.5f, ry, em, opt.ink);

                        // Augmentation dots on rests
                        for (int d = 0; d < ev.duration.dots; ++d)
                        {
                            emit_music_glyph(page, fonts, smufl::kAugmentationDot,
                                             g.x + rw * 0.5f + (0.45f + static_cast<float>(d) * 0.55f) * sp,
                                             y_for_pos(y_bot, sp, 5), em, opt.ink);
                        }
                        ehit.y0 = y_top + 0.5f * sp;
                        ehit.y1 = y_bot - 0.5f * sp;
                        result.events.push_back(std::move(ehit));
                        continue;
                    }

                    // Render notes in chord
                    const uint32_t nh_cp = notehead_codepoint(ev.duration.base);
                    int min_pos = 999;
                    int max_pos = -999;
                    float min_y = 1e9f;
                    float max_y = -1e9f;
                    float right_edge = g.x;

                    for (size_t ni = 0; ni < g.notes.size(); ++ni)
                    {
                        const auto& ng = g.notes[ni];
                        min_pos = std::min(min_pos, ng.staff_pos);
                        max_pos = std::max(max_pos, ng.staff_pos);
                        min_y = std::min(min_y, ng.cy);
                        max_y = std::max(max_y, ng.cy);
                        right_edge = std::max(right_edge, ng.head_x + ng.head_w);

                        // Accidental
                        if (ng.show_accidental)
                        {
                            emit_music_glyph(page, fonts, accidental_codepoint(ng.acc_alter), ng.acc_x, ng.cy, em,
                                             opt.ink);
                        }

                        // Notehead
                        emit_music_glyph(page, fonts, nh_cp, ng.head_x, ng.cy, em, opt.ink);

                        // Augmentation dots
                        const int dot_pos = (ng.staff_pos % 2 == 0) ? (ng.staff_pos + 1) : ng.staff_pos;
                        const float dot_y = y_for_pos(y_bot, sp, dot_pos);
                        for (int d = 0; d < ev.duration.dots; ++d)
                        {
                            const float dx = right_edge + (0.45f + static_cast<float>(d) * 0.55f) * sp;
                            emit_music_glyph(page, fonts, smufl::kAugmentationDot, dx, dot_y, em, opt.ink);
                        }

                        // Note hit entry
                        NoteHit nh;
                        nh.note_idx = ni;
                        nh.cx = ng.cx;
                        nh.cy = ng.cy;
                        nh.radius_x = ng.head_w * 0.65f;
                        nh.radius_y = sp * 0.6f;
                        nh.staff_pos = ng.staff_pos;
                        nh.pitch = ev.notes[ni].pitch;
                        ehit.notes.push_back(nh);
                    }

                    // Ledger lines above (pos >= 10) and below (pos <= -2)
                    const float ledger_thick = 0.16f * sp;
                    const float lx0 = g.x - g.notes[0].head_w * 0.5f - 0.35f * sp;
                    const float lx1 = right_edge + 0.35f * sp;
                    for (int p = -2; p >= min_pos; p -= 2)
                    {
                        const float ly = y_for_pos(y_bot, sp, p);
                        page.lines.push_back(LineCmd{lx0, ly, lx1, ly, ledger_thick, opt.ink});
                    }
                    for (int p = 10; p <= max_pos; p += 2)
                    {
                        const float ly = y_for_pos(y_bot, sp, p);
                        page.lines.push_back(LineCmd{lx0, ly, lx1, ly, ledger_thick, opt.ink});
                    }

                    // Stems & flags (whole notes have no stem)
                    if (ev.duration.base != DurationBase::Whole)
                    {
                        if (!g.beamed)
                        {
                            const float head_w = nh_black_w;
                            g.stem_x = g.stem_up ? (g.x + head_w * 0.5f - stem_w * 0.5f)
                                                 : (g.x - head_w * 0.5f + stem_w * 0.5f);
                            g.stem_y_start = g.stem_up ? g.notes.front().cy : g.notes.back().cy;
                            const float base_tip = (g.stem_up ? g.notes.back().cy : g.notes.front().cy) +
                                                   (g.stem_up ? -3.4f * sp : 3.4f * sp);
                            const float mid_line = y_for_pos(y_bot, sp, 4);
                            g.stem_y_tip = g.stem_up ? std::min(base_tip, mid_line) : std::max(base_tip, mid_line);
                        }

                        page.lines.push_back(
                            LineCmd{g.stem_x, g.stem_y_start, g.stem_x, g.stem_y_tip, stem_w, opt.ink});

                        if (!g.beamed && ev.duration.beam_level() > 0)
                        {
                            const uint32_t fcp = flag_codepoint(ev.duration.base, g.stem_up);
                            if (fcp != 0)
                            {
                                emit_music_glyph(page, fonts, fcp, g.stem_x - stem_w * 0.5f, g.stem_y_tip, em, opt.ink);
                            }
                        }
                        min_y = std::min(min_y, std::min(g.stem_y_start, g.stem_y_tip));
                        max_y = std::max(max_y, std::max(g.stem_y_start, g.stem_y_tip));
                    }

                    // Articulations (placed on notehead side away from stem)
                    if (ev.articulations != ArticNone)
                    {
                        const bool above = !g.stem_up;
                        float ay = above ? (std::min(y_top, g.notes.back().cy) - 1.25f * sp)
                                         : (std::max(y_bot, g.notes.front().cy) + 1.25f * sp);
                        const float step_y = above ? -1.1f * sp : 1.1f * sp;
                        if (ev.articulations & ArticStaccato)
                        {
                            emit_music_glyph(page, fonts,
                                             above ? smufl::kArticStaccatoAbove : smufl::kArticStaccatoBelow, g.x, ay,
                                             em, opt.ink);
                            ay += step_y;
                        }
                        if (ev.articulations & ArticTenuto)
                        {
                            emit_music_glyph(page, fonts, above ? smufl::kArticTenutoAbove : smufl::kArticTenutoBelow,
                                             g.x, ay, em, opt.ink);
                            ay += step_y;
                        }
                        if (ev.articulations & ArticAccent)
                        {
                            emit_music_glyph(page, fonts, above ? smufl::kArticAccentAbove : smufl::kArticAccentBelow,
                                             g.x, ay, em, opt.ink);
                            ay += step_y;
                        }
                        if (ev.articulations & ArticFermata)
                        {
                            const float fy = std::min(y_top, min_y) - 1.6f * sp;
                            emit_music_glyph(page, fonts, smufl::kFermataAbove, g.x, fy, em, opt.ink);
                        }
                    }

                    // Dynamics (below staff)
                    if (ev.dynamic != Dynamic::None)
                    {
                        const uint32_t dcp = dynamic_codepoint(ev.dynamic);
                        const float dy = std::max(y_bot, max_y) + 2.8f * sp;
                        emit_music_glyph(page, fonts, dcp, g.x - 0.8f * sp, dy, em * 0.92f, opt.ink);
                    }

                    // Resolve incoming ties & start outgoing ties
                    for (size_t ni = 0; ni < ev.notes.size(); ++ni)
                    {
                        const auto& n = ev.notes[ni];
                        const auto& ng = g.notes[ni];
                        if (n.tie_end)
                        {
                            for (auto it = open_ties[si].begin(); it != open_ties[si].end(); ++it)
                            {
                                if (it->pitch == n.pitch)
                                {
                                    const float tx1 = ng.head_x - 0.15f * sp;
                                    const float ty1 = ng.cy + (it->curve_up ? -0.45f * sp : 0.45f * sp);
                                    if (it->system_idx == sys_idx && it->page_idx == page_idx)
                                    {
                                        emit_slur_or_tie(page, it->x, it->y, tx1, ty1, it->curve_up, sp, opt.ink, true);
                                    }
                                    else
                                    {
                                        // Cross-system tie: draw continuation stub into this note
                                        emit_slur_or_tie(page, content_x0 - 0.6f * sp, ty1, tx1, ty1, it->curve_up, sp,
                                                         opt.ink, true);
                                    }
                                    open_ties[si].erase(it);
                                    break;
                                }
                            }
                        }
                        if (n.tie_start)
                        {
                            const bool curve_up = !g.stem_up;
                            const float tx0 = ng.head_x + ng.head_w + 0.15f * sp;
                            const float ty0 = ng.cy + (curve_up ? -0.45f * sp : 0.45f * sp);
                            open_ties[si].push_back(OpenTie{n.pitch, page_idx, sys_idx, tx0, ty0, curve_up});
                        }
                    }

                    // Slurs
                    if (ev.slur_start)
                    {
                        const bool curve_up = !g.stem_up;
                        const float sy = curve_up ? (g.notes.back().cy - 1.0f * sp) : (g.notes.front().cy + 1.0f * sp);
                        open_slurs[si] = OpenSlur{true, page_idx, sys_idx, g.x, sy, curve_up};
                    }
                    if (ev.slur_end && open_slurs[si].active)
                    {
                        const auto& sl = open_slurs[si];
                        const float sy1 =
                            sl.curve_up ? (g.notes.back().cy - 1.0f * sp) : (g.notes.front().cy + 1.0f * sp);
                        if (sl.system_idx == sys_idx && sl.page_idx == page_idx)
                        {
                            emit_slur_or_tie(page, sl.x, sl.y, g.x, sy1, sl.curve_up, sp, opt.ink, false);
                        }
                        else
                        {
                            emit_slur_or_tie(page, content_x0 - 0.5f * sp, sy1, g.x, sy1, sl.curve_up, sp, opt.ink,
                                             false);
                        }
                        open_slurs[si].active = false;
                    }

                    ehit.y0 = std::min(y_top, min_y) - 0.8f * sp;
                    ehit.y1 = std::max(y_bot, max_y) + 0.8f * sp;
                    result.events.push_back(std::move(ehit));
                }

                // Tuplet brackets & ratio labels
                {
                    size_t ei = 0;
                    while (ei < m.events.size())
                    {
                        if (!m.events[ei].tuplet.active())
                        {
                            ++ei;
                            continue;
                        }
                        const int tid = m.events[ei].tuplet.group_id;
                        const int actual = m.events[ei].tuplet.actual;
                        const int normal = m.events[ei].tuplet.normal;
                        size_t ej = ei;
                        while (ej + 1 < m.events.size() && m.events[ej + 1].tuplet.group_id == tid)
                        {
                            ++ej;
                        }

                        // Place bracket above or below based on predominant stem side
                        bool all_beamed_same = true;
                        float top_y = y_top;
                        for (size_t k = ei; k <= ej; ++k)
                        {
                            if (!geoms[k].beamed)
                            {
                                all_beamed_same = false;
                            }
                            if (!m.events[k].is_rest && !geoms[k].notes.empty())
                            {
                                top_y = std::min(top_y,
                                                 std::min(geoms[k].notes.back().cy - 0.6f * sp, geoms[k].stem_y_tip));
                            }
                        }
                        const float by = top_y - 2.1f * sp;
                        const float bx0 = geoms[ei].x - 0.6f * sp;
                        const float bx1 = geoms[ej].x + 0.6f * sp;
                        const float bmid = 0.5f * (bx0 + bx1);
                        const std::string label = (actual == 3 && normal == 2)
                                                      ? "3"
                                                      : (std::to_string(actual) + ":" + std::to_string(normal));

                        emit_text(page, fonts, FontKind::Text, label, bmid, by + 0.35f * sp, 8.5f, opt.ink, 0.5f);

                        if (!all_beamed_same || ej > ei)
                        {
                            const float gap = (label.size() > 1 ? 1.8f : 0.9f) * sp;
                            const float hook = 0.65f * sp;
                            const float bt = 0.14f * sp;
                            if (bmid - gap > bx0)
                            {
                                page.lines.push_back(LineCmd{bx0, by + hook, bx0, by, bt, opt.ink});
                                page.lines.push_back(LineCmd{bx0, by, bmid - gap, by, bt, opt.ink});
                            }
                            if (bx1 > bmid + gap)
                            {
                                page.lines.push_back(LineCmd{bmid + gap, by, bx1, by, bt, opt.ink});
                                page.lines.push_back(LineCmd{bx1, by, bx1, by + hook, bt, opt.ink});
                            }
                        }
                        ei = ej + 1;
                    }
                }
            }

            // End barline for this measure column (spanning all staves in system)
            Barline end_bl = Barline::Normal;
            if (score.staves[0].measures.size() > mi)
            {
                end_bl = score.staves[0].measures[mi].end_barline;
            }
            emit_barline(page, end_bl, col_x1, y_sys_top, y_sys_bot, sp, opt.ink, true, staff_bots);

            col_x = col_x1;
        }

        // Trailing tie stubs if a tie crosses system end
        for (size_t si = 0; si < num_staves; ++si)
        {
            for (const auto& ot : open_ties[si])
            {
                if (ot.system_idx == sys_idx && ot.page_idx == page_idx)
                {
                    emit_slur_or_tie(page, ot.x, ot.y, sys_x1 - 0.3f * sp, ot.y, ot.curve_up, sp, opt.ink, true);
                }
            }
        }

        cursor_y = y_sys_bot + system_gap;
    }

    // Page numbers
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
