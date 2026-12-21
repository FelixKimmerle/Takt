#include "editor_state.hpp"

#include "settings.hpp"

#include <algorithm>
#include <compare>
#include <iterator>
#include <map>
#include <optional>
#include <tuple>
#include <utility>

namespace takt::ui
{
namespace
{

Pitch diatonic_shift(const Pitch& p, int steps, const KeySignature& key)
{
    Pitch np = Pitch::from_diatonic(std::clamp(p.diatonic_index() + steps, 14, 62));
    np.alter = key.default_alter(np.step);
    return np;
}

void chromatic_shift(Pitch& p, int semitones, const KeySignature& key)
{
    const int new_alt = p.alter + semitones;
    if (new_alt >= -2 && new_alt <= 2)
    {
        p.alter = new_alt;
    }
    else
    {
        static constexpr Step kChromStep[12] = {Step::C, Step::C, Step::D, Step::D, Step::E, Step::F,
                                                Step::F, Step::G, Step::G, Step::A, Step::A, Step::B};
        static constexpr int kChromAlt[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
        const int target_midi = std::clamp(p.midi_note() + semitones, 21, 108);
        p.step = kChromStep[target_midi % 12];
        p.octave = (target_midi / 12) - 1;
        p.alter = kChromAlt[target_midi % 12];
    }
    // A natural is only written where the key signature says otherwise ("F=4" in G major).
    p.force_accidental = p.alter == 0 && key.default_alter(p.step) != 0;
}

// Position of an event within one staff.
struct EventPos
{
    size_t measure = 0;
    size_t event = 0;
    auto operator<=>(const EventPos&) const = default;
};

struct SlurSpan
{
    EventPos start;
    EventPos end;
};

Event& event_at(Staff& staff, EventPos pos)
{
    return staff.measures[pos.measure].events[pos.event];
}

// All complete slurs of a staff in order. Slurs do not nest; one may start where another ends.
std::vector<SlurSpan> find_slurs(const Staff& staff)
{
    std::vector<SlurSpan> spans;
    std::optional<EventPos> open;
    for (size_t mi = 0; mi < staff.measures.size(); ++mi)
    {
        const auto& events = staff.measures[mi].events;
        for (size_t ei = 0; ei < events.size(); ++ei)
        {
            const EventPos pos{mi, ei};
            const bool closes = events[ei].slur_end && open.has_value();
            if (closes)
            {
                spans.push_back({*open, pos});
                open.reset();
            }
            if (events[ei].slur_start && (closes || !events[ei].slur_end))
            {
                open = pos;
            }
        }
    }
    return spans;
}

// The slur over the event at `pos`; where two meet, the one that starts there.
std::optional<SlurSpan> slur_over(const Staff& staff, EventPos pos)
{
    std::optional<SlurSpan> found;
    for (const SlurSpan& span : find_slurs(staff))
    {
        if (span.start <= pos && pos <= span.end)
        {
            found = span;
        }
    }
    return found;
}

// The nearest note or chord after (direction > 0) or before `pos`, across barlines.
std::optional<EventPos> neighbor_note(const Staff& staff, EventPos pos, int direction)
{
    std::optional<EventPos> before;
    for (size_t mi = 0; mi < staff.measures.size(); ++mi)
    {
        const auto& events = staff.measures[mi].events;
        for (size_t ei = 0; ei < events.size(); ++ei)
        {
            const EventPos cur{mi, ei};
            if (events[ei].is_rest || cur == pos)
            {
                continue;
            }
            if (cur > pos)
            {
                return direction > 0 ? cur : before;
            }
            if (direction < 0)
            {
                before = cur;
            }
        }
    }
    return before;
}

void remove_slur(Staff& staff, const SlurSpan& span)
{
    event_at(staff, span.start).slur_start = false;
    event_at(staff, span.end).slur_end = false;
}

// Slurs first..last, replacing slurs (and leftover slur marks) that overlap the range.
void add_slur(Staff& staff, EventPos first, EventPos last)
{
    for (const SlurSpan& span : find_slurs(staff))
    {
        if (span.start < last && first < span.end)
        {
            remove_slur(staff, span);
        }
    }
    for (size_t mi = first.measure; mi <= last.measure; ++mi)
    {
        auto& events = staff.measures[mi].events;
        for (size_t ei = 0; ei < events.size(); ++ei)
        {
            const EventPos pos{mi, ei};
            if (first <= pos && pos < last)
            {
                events[ei].slur_start = false;
            }
            if (first < pos && pos <= last)
            {
                events[ei].slur_end = false;
            }
        }
    }
    event_at(staff, first).slur_start = true;
    event_at(staff, last).slur_end = true;
}

} // namespace

template <typename Op> bool EditorState::apply_to_multi_selection(Op op)
{
    if (!has_multi_selection() || batch_depth_ > 0)
    {
        return false;
    }
    ++batch_depth_;
    batch_undo_pushed_ = false;
    batch_dirty_ = false;
    const std::vector<Selection> targets = multi_sel;
    for (auto it = targets.rbegin(); it != targets.rend(); ++it)
    {
        sel = *it;
        sel.note_idx = 0;
        if (selected_event())
        {
            op();
        }
    }
    --batch_depth_;
    sel = targets.front();
    sel.note_idx = 0;
    clamp_selection();
    if (batch_dirty_)
    {
        commit_visual_edit();
    }
    return true;
}

int export_format_for_extension(const std::string& ext)
{
    if (ext == ".jpeg")
    {
        return kExportJpg;
    }
    for (int i = 0; i < kExportFormatCount; ++i)
    {
        if (ext == kExportFormatExts[i])
        {
            return i;
        }
    }
    return -1;
}

bool EditorState::is_event_selected(size_t staff_idx, size_t measure_idx, size_t event_idx) const
{
    for (const auto& s : multi_sel)
    {
        if (s.staff_idx == staff_idx && s.measure_idx == measure_idx && s.event_idx == event_idx)
        {
            return true;
        }
    }
    return false;
}

void EditorState::toggle_multi_selection(size_t staff_idx, size_t measure_idx, size_t event_idx)
{
    if (multi_sel.empty() && sel.valid)
    {
        multi_sel.push_back(Selection{true, sel.staff_idx, sel.measure_idx, sel.event_idx, 0});
    }
    const auto it =
        std::find_if(multi_sel.begin(), multi_sel.end(),
                     [&](const Selection& s)
                     {
                         return s.staff_idx == staff_idx && s.measure_idx == measure_idx && s.event_idx == event_idx;
                     });
    if (it != multi_sel.end())
    {
        multi_sel.erase(it);
    }
    else
    {
        multi_sel.push_back(Selection{true, staff_idx, measure_idx, event_idx, 0});
    }
    sort_multi_selection();
}

void EditorState::add_to_multi_selection(size_t staff_idx, size_t measure_idx, size_t event_idx)
{
    if (!is_event_selected(staff_idx, measure_idx, event_idx))
    {
        multi_sel.push_back(Selection{true, staff_idx, measure_idx, event_idx, 0});
    }
}

void EditorState::sort_multi_selection()
{
    std::sort(multi_sel.begin(), multi_sel.end(),
              [](const Selection& a, const Selection& b)
              {
                  return std::tie(a.staff_idx, a.measure_idx, a.event_idx) <
                         std::tie(b.staff_idx, b.measure_idx, b.event_idx);
              });
    if (!multi_sel.empty())
    {
        sel = multi_sel.front();
    }
}

void EditorState::new_document(Score s)
{
    set_score(std::move(s));
    current_file_path.clear();
    has_file_mtime = false;
    export_path = std::string("score") + kExportFormatExts[export_format_idx];
}

void EditorState::set_document(Score s, std::string source)
{
    score = std::move(s);
    takt_source = std::move(source);
    last_valid_source = takt_source;
    source_text_replaced = true;
    source_analysis = analyze_takt(takt_source);
    source_errors.clear();
    clamp_selection();
    layout_dirty = true;
    synth_dirty = true;
    textures_dirty = true;
}

void EditorState::set_score(Score s, bool clear_history)
{
    s.ensure_non_empty();
    std::string text = format_serialized(s);
    // Re-parse so every measure knows its source line (needed by later visual edits).
    ParseResult parsed = parse_takt(text);
    set_document(parsed.ok ? std::move(parsed.score) : std::move(s), std::move(text));
    if (clear_history)
    {
        undo_stack.clear();
        redo_stack.clear();
        typing_step_open_ = false;
    }
    multi_sel.clear();
    sel = {};
    if (!score.staves.empty() && !score.staves[0].measures.empty() && !score.staves[0].measures[0].events.empty())
    {
        sel = {true, 0, 0, 0, 0};
    }
}

void EditorState::open_source(std::string text, ParseResult parsed)
{
    // set_score() resets selection and history but re-serializes; keep the parsed score itself so
    // its measures point at lines of `text`, which later visual edits rewrite.
    Score file_score = parsed.score;
    file_score.ensure_non_empty();
    set_score(std::move(parsed.score));
    score = std::move(file_score);
    takt_source = std::move(text);
    last_valid_source = takt_source;
    source_analysis = analyze_takt(takt_source);
    source_errors = std::move(parsed.errors);
}

void EditorState::push_undo()
{
    if (batch_depth_ > 0)
    {
        if (batch_undo_pushed_)
        {
            return; // a batch edit is one undo step
        }
        batch_undo_pushed_ = true;
    }
    push_snapshot(snapshot());
}

void EditorState::begin_continuous_edit()
{
    pending_snapshot_ = snapshot();
}

void EditorState::commit_continuous_edit()
{
    if (pending_snapshot_)
    {
        push_snapshot(std::move(*pending_snapshot_)); // first change of this interaction
    }
    commit_visual_edit();
}

EditorState::Snapshot EditorState::snapshot() const
{
    return Snapshot{score, takt_source, last_valid_source};
}

void EditorState::push_snapshot(Snapshot snap)
{
    typing_step_open_ = false;
    pending_snapshot_.reset();
    undo_stack.push_back(std::move(snap));
    if (undo_stack.size() > 100)
    {
        undo_stack.erase(undo_stack.begin());
    }
    redo_stack.clear();
}

void EditorState::restore(Snapshot snap)
{
    typing_step_open_ = false;
    pending_snapshot_.reset();
    score = std::move(snap.score);
    takt_source = std::move(snap.source);
    last_valid_source = std::move(snap.valid_source);
    source_text_replaced = true;
    source_analysis = analyze_takt(takt_source);
    source_errors = takt_source == last_valid_source ? std::vector<ParseError>{} : parse_takt(takt_source).errors;
    clamp_selection();
    layout_dirty = true;
    synth_dirty = true;
    textures_dirty = true;
}

void EditorState::record_source_typing(const std::string& text_before, double now_sec)
{
    if (!typing_step_open_ || now_sec - last_typing_sec_ > 1.0)
    {
        push_snapshot(Snapshot{score, text_before, last_valid_source});
        typing_step_open_ = true;
    }
    last_typing_sec_ = now_sec;
    if (std::count(text_before.begin(), text_before.end(), '\n') !=
        std::count(takt_source.begin(), takt_source.end(), '\n'))
    {
        typing_step_open_ = false; // the next keystroke after Enter (or a joined line) is a new step
    }
}

void EditorState::change_source_font_size(int steps)
{
    source_font_px = steps == 0
                         ? kMonoFontPx
                         : std::clamp(source_font_px + static_cast<float>(steps), kMinSourceFontPx, kMaxSourceFontPx);
}

void EditorState::change_ui_size(int direction)
{
    static constexpr float kSteps[] = {0.75f, 0.9f, 1.0f, 1.1f, 1.25f, 1.5f, 1.75f, 2.0f, 2.25f, 2.5f};
    if (direction == 0)
    {
        ui_size = 1.0f;
    }
    else if (direction > 0)
    {
        // The next preset above the current size (a hand-edited 1.3 goes to 1.5).
        const auto* next = std::upper_bound(std::begin(kSteps), std::end(kSteps), ui_size + 0.001f);
        if (next != std::end(kSteps) && *next <= max_ui_size + 0.001f)
        {
            ui_size = *next;
        }
    }
    else
    {
        const auto* below = std::lower_bound(std::begin(kSteps), std::end(kSteps), ui_size - 0.001f);
        ui_size = below == std::begin(kSteps) ? kMinUiSize : *(below - 1);
    }
}

bool EditorState::replace_source_text(std::string text)
{
    if (text == takt_source)
    {
        return false;
    }
    push_undo();
    takt_source = std::move(text);
    source_text_replaced = true;
    apply_source_edit();
    return true;
}

bool EditorState::undo()
{
    multi_sel.clear(); // indices would be stale
    if (undo_stack.empty())
    {
        return false;
    }
    redo_stack.push_back(snapshot());
    Snapshot snap = std::move(undo_stack.back());
    undo_stack.pop_back();
    restore(std::move(snap));
    return true;
}

bool EditorState::redo()
{
    multi_sel.clear(); // indices would be stale
    if (redo_stack.empty())
    {
        return false;
    }
    undo_stack.push_back(snapshot());
    Snapshot snap = std::move(redo_stack.back());
    redo_stack.pop_back();
    restore(std::move(snap));
    return true;
}

void EditorState::commit_visual_edit()
{
    if (batch_depth_ > 0)
    {
        batch_dirty_ = true; // committed once when the batch ends
        return;
    }
    score.ensure_non_empty();
    score.relink_ties();
    // Rewrite the last valid source instead of regenerating it, so comments survive.
    std::string text = update_takt_source(last_valid_source, score);
    ParseResult parsed = parse_takt(text);
    if (parsed.ok && serialize_takt(parsed.score) == serialize_takt(score))
    {
        set_document(std::move(parsed.score), std::move(text)); // fresh measure source lines
    }
    else
    {
        set_document(score, std::move(text));
    }
}

void EditorState::apply_source_edit()
{
    source_analysis = analyze_takt(takt_source);
    ParseResult parsed = parse_takt(takt_source);
    source_errors = parsed.errors;
    if (parsed.ok)
    {
        score = std::move(parsed.score);
        last_valid_source = takt_source;
        clamp_selection();
        layout_dirty = true;
        synth_dirty = true;
        textures_dirty = true;
    }
}

void EditorState::format_source(double now_sec)
{
    const FormatResult result = format_takt_source(takt_source);
    if (!result.ok)
    {
        set_status("Format: " + result.error, now_sec, 4.0);
        return;
    }
    if (!result.changed || !replace_source_text(result.text))
    {
        set_status("Already formatted", now_sec);
        return;
    }
    set_status("Formatted source", now_sec);
}

void EditorState::set_status(std::string msg, double now_sec, double duration_s)
{
    status_msg = std::move(msg);
    status_msg_until = now_sec + duration_s;
}

Event* EditorState::selected_event()
{
    if (!sel.valid || sel.staff_idx >= score.staves.size())
    {
        return nullptr;
    }
    auto& st = score.staves[sel.staff_idx];
    if (sel.measure_idx >= st.measures.size())
    {
        return nullptr;
    }
    auto& m = st.measures[sel.measure_idx];
    if (sel.event_idx >= m.events.size())
    {
        return nullptr;
    }
    return &m.events[sel.event_idx];
}

Note* EditorState::selected_note()
{
    Event* ev = selected_event();
    if (!ev || ev->is_rest || ev->notes.empty())
    {
        return nullptr;
    }
    const size_t idx = std::min(sel.note_idx, ev->notes.size() - 1);
    sel.note_idx = idx;
    return &ev->notes[idx];
}

void EditorState::clamp_selection()
{
    if (!sel.valid)
    {
        return;
    }
    if (score.staves.empty())
    {
        sel.valid = false;
        return;
    }
    sel.staff_idx = std::min(sel.staff_idx, score.staves.size() - 1);
    auto& st = score.staves[sel.staff_idx];
    if (st.measures.empty())
    {
        sel.valid = false;
        return;
    }
    sel.measure_idx = std::min(sel.measure_idx, st.measures.size() - 1);
    auto& m = st.measures[sel.measure_idx];
    if (m.events.empty())
    {
        sel.valid = false;
        return;
    }
    sel.event_idx = std::min(sel.event_idx, m.events.size() - 1);
    const auto& ev = m.events[sel.event_idx];
    if (!ev.is_rest && !ev.notes.empty())
    {
        sel.note_idx = std::min(sel.note_idx, ev.notes.size() - 1);
    }
    else
    {
        sel.note_idx = 0;
    }
}

void EditorState::navigate_event(int delta)
{
    multi_sel.clear(); // indices would be stale
    if (score.staves.empty())
    {
        return;
    }
    if (!sel.valid)
    {
        sel = {true, 0, 0, 0, 0};
        clamp_selection();
        return;
    }

    const auto& st = score.staves[sel.staff_idx];
    if (delta > 0)
    {
        if (sel.event_idx + 1 < st.measures[sel.measure_idx].events.size())
        {
            ++sel.event_idx;
        }
        else if (sel.measure_idx + 1 < st.measures.size())
        {
            ++sel.measure_idx;
            sel.event_idx = 0;
        }
    }
    else if (delta < 0)
    {
        if (sel.event_idx > 0)
        {
            --sel.event_idx;
        }
        else if (sel.measure_idx > 0)
        {
            --sel.measure_idx;
            const auto& pm = st.measures[sel.measure_idx];
            sel.event_idx = pm.events.empty() ? 0 : (pm.events.size() - 1);
        }
    }
    sel.note_idx = 0;
    clamp_selection();
    if (Note* n = selected_note())
    {
        preview_pitch(n->pitch, sel.staff_idx);
    }
}

bool EditorState::navigate_note_event(int delta)
{
    if (!sel.valid || sel.staff_idx >= score.staves.size() || delta == 0)
    {
        return false;
    }
    const auto& st = score.staves[sel.staff_idx];
    const int step = (delta > 0) ? 1 : -1;
    int mi = static_cast<int>(sel.measure_idx);
    int ei = static_cast<int>(sel.event_idx) + step;

    while (mi >= 0 && mi < static_cast<int>(st.measures.size()))
    {
        const auto& evs = st.measures[static_cast<size_t>(mi)].events;
        while (ei >= 0 && ei < static_cast<int>(evs.size()))
        {
            if (!evs[static_cast<size_t>(ei)].is_rest && !evs[static_cast<size_t>(ei)].notes.empty())
            {
                sel.measure_idx = static_cast<size_t>(mi);
                sel.event_idx = static_cast<size_t>(ei);
                sel.note_idx = 0;
                if (Note* n = selected_note())
                {
                    preview_pitch(n->pitch, sel.staff_idx);
                }
                return true;
            }
            ei += step;
        }
        mi += step;
        if (mi >= 0 && mi < static_cast<int>(st.measures.size()))
        {
            const auto& next_evs = st.measures[static_cast<size_t>(mi)].events;
            ei = (step > 0) ? 0 : (static_cast<int>(next_evs.size()) - 1);
        }
    }
    return false;
}

void EditorState::preview_pitch(const Pitch& p, size_t staff_idx)
{
    if (!synth || batch_depth_ > 0)
    {
        return;
    }
    InstrumentPreset preset = score.default_instrument;
    if (staff_idx < score.staves.size())
    {
        preset = score.staves[staff_idx].instrument;
    }
    synth->trigger_preview_note(p, preset, 0.32f, 0.62f);
}

void EditorState::insert_event_at(size_t staff_idx, size_t measure_idx, size_t insert_idx, const Pitch& pitch,
                                  bool is_rest, bool stack_chord)
{
    multi_sel.clear(); // indices would be stale
    if (staff_idx >= score.staves.size())
    {
        return;
    }
    auto& st = score.staves[staff_idx];
    while (st.measures.size() <= measure_idx)
    {
        st.measures.push_back(Measure{});
    }
    auto& m = st.measures[measure_idx];

    push_undo();

    // If stacking into an existing chord event at insert_idx
    if (stack_chord && !is_rest && insert_idx < m.events.size() && !m.events[insert_idx].is_rest)
    {
        auto& ev = m.events[insert_idx];
        bool exists = false;
        for (const auto& n : ev.notes)
        {
            if (n.pitch == pitch)
            {
                exists = true;
                break;
            }
        }
        if (!exists)
        {
            Note n;
            n.pitch = pitch;
            ev.notes.push_back(n);
            ev.sort_notes();
            sel = {true, staff_idx, measure_idx, insert_idx, 0};
            for (size_t i = 0; i < ev.notes.size(); ++i)
            {
                if (ev.notes[i].pitch == pitch)
                {
                    sel.note_idx = i;
                    break;
                }
            }
            preview_pitch(pitch, staff_idx);
            commit_visual_edit();
        }
        return;
    }

    // Replace lone whole-measure rest when inserting the first real event
    if (m.events.size() == 1 && m.events[0].is_whole_measure_rest)
    {
        m.events.clear();
        insert_idx = 0;
    }

    Event ev;
    ev.is_rest = is_rest;
    ev.duration = input_duration;
    if (!is_rest)
    {
        Note n;
        n.pitch = pitch;
        if (input_accidental >= -2 && input_accidental <= 2)
        {
            n.pitch.alter = input_accidental;
            if (input_accidental == 0)
            {
                n.pitch.force_accidental = true;
            }
        }
        ev.notes.push_back(n);
    }

    insert_idx = std::min(insert_idx, m.events.size());
    m.events.insert(m.events.begin() + static_cast<ptrdiff_t>(insert_idx), ev);
    sel = {true, staff_idx, measure_idx, insert_idx, 0};
    if (!is_rest)
    {
        preview_pitch(m.events[insert_idx].notes[0].pitch, staff_idx);
    }
    commit_visual_edit();
}

void EditorState::add_pitch_to_selected_chord(const Pitch& pitch)
{
    Event* ev = selected_event();
    if (!ev || ev->is_rest)
    {
        return;
    }
    for (const auto& n : ev->notes)
    {
        if (n.pitch == pitch)
        {
            return;
        }
    }
    push_undo();
    Note n;
    n.pitch = pitch;
    ev->notes.push_back(n);
    sort_selected_chord(pitch);
    preview_pitch(pitch, sel.staff_idx);
    commit_visual_edit();
}

void EditorState::remove_selected_note_from_chord()
{
    Event* ev = selected_event();
    if (!ev || ev->is_rest || ev->notes.size() <= 1)
    {
        return;
    }
    push_undo();
    const size_t idx = std::min(sel.note_idx, ev->notes.size() - 1);
    ev->notes.erase(ev->notes.begin() + static_cast<ptrdiff_t>(idx));
    sel.note_idx = (idx > 0) ? (idx - 1) : 0;
    commit_visual_edit();
}

void EditorState::sort_selected_chord(const Pitch& keep_selected)
{
    Event* ev = selected_event();
    ev->sort_notes();
    for (size_t i = 0; i < ev->notes.size(); ++i)
    {
        if (ev->notes[i].pitch == keep_selected)
        {
            sel.note_idx = i;
            break;
        }
    }
}

void EditorState::transpose_selected_diatonic(int steps)
{
    // Rectangle selection: move every note of every selected event (chords keep their shape).
    if (apply_to_multi_selection(
            [&]
            {
                Event* ev = selected_event();
                if (ev->is_rest)
                {
                    return;
                }
                push_undo();
                const KeySignature ks = score.effective_key(sel.staff_idx, sel.measure_idx);
                for (auto& note : ev->notes)
                {
                    note.pitch = diatonic_shift(note.pitch, steps, ks);
                }
                ev->sort_notes();
                commit_visual_edit();
            }))
    {
        return;
    }
    Note* n = selected_note();
    if (!n)
    {
        return;
    }
    push_undo();
    const Pitch np = diatonic_shift(n->pitch, steps, score.effective_key(sel.staff_idx, sel.measure_idx));
    n->pitch = np;
    sort_selected_chord(np);
    preview_pitch(np, sel.staff_idx);
    commit_visual_edit();
}

void EditorState::transpose_selected_chromatic(int semitones)
{
    if (apply_to_multi_selection(
            [&]
            {
                Event* ev = selected_event();
                if (ev->is_rest)
                {
                    return;
                }
                push_undo();
                for (auto& note : ev->notes)
                {
                    chromatic_shift(note.pitch, semitones, score.effective_key(sel.staff_idx, sel.measure_idx));
                }
                ev->sort_notes();
                commit_visual_edit();
            }))
    {
        return;
    }
    Note* n = selected_note();
    if (!n)
    {
        return;
    }
    push_undo();
    chromatic_shift(n->pitch, semitones, score.effective_key(sel.staff_idx, sel.measure_idx));
    const Pitch np = n->pitch;
    sort_selected_chord(np);
    preview_pitch(np, sel.staff_idx);
    commit_visual_edit();
}

void EditorState::set_selected_staff_pos(int staff_pos, bool push_history)
{
    Note* n = selected_note();
    if (!n)
    {
        return;
    }
    staff_pos = std::clamp(staff_pos, -12, 22);
    const Clef clef = score.effective_clef(sel.staff_idx, sel.measure_idx);
    const KeySignature ks = score.effective_key(sel.staff_idx, sel.measure_idx);
    const Pitch np = Score::staff_pos_to_pitch(staff_pos, clef, ks);
    if (n->pitch == np)
    {
        return;
    }
    if (push_history)
    {
        push_undo();
    }
    n->pitch = np;
    sort_selected_chord(np);
    preview_pitch(np, sel.staff_idx);
    commit_visual_edit();
}

void EditorState::set_selected_accidental(int alter, bool force_natural)
{
    if (apply_to_multi_selection(
            [&]
            {
                push_undo();
                for (auto& note : selected_event()->notes)
                {
                    note.pitch.alter = std::clamp(alter, -2, 2);
                    note.pitch.force_accidental = force_natural && alter == 0;
                }
                selected_event()->sort_notes();
                commit_visual_edit();
            }))
    {
        return;
    }
    Note* n = selected_note();
    if (!n)
    {
        return;
    }
    push_undo();
    n->pitch.alter = std::clamp(alter, -2, 2);
    // .takt can only force naturals ("F=4"); a written sharp or flat is never a courtesy accidental.
    n->pitch.force_accidental = force_natural && alter == 0;
    const Pitch np = n->pitch;
    sort_selected_chord(np);
    preview_pitch(np, sel.staff_idx);
    commit_visual_edit();
}

void EditorState::clear_selected_accidental()
{
    if (apply_to_multi_selection(
            [&]
            {
                push_undo();
                const KeySignature ks = score.effective_key(sel.staff_idx, sel.measure_idx);
                for (auto& note : selected_event()->notes)
                {
                    note.pitch.alter = ks.default_alter(note.pitch.step);
                    note.pitch.force_accidental = false;
                }
                selected_event()->sort_notes();
                commit_visual_edit();
            }))
    {
        return;
    }
    if (const Note* n = selected_note())
    {
        const KeySignature ks = score.effective_key(sel.staff_idx, sel.measure_idx);
        set_selected_accidental(ks.default_alter(n->pitch.step));
    }
}

bool EditorState::selected_note_has_accidental()
{
    const Note* n = selected_note();
    return n && (n->pitch.force_accidental ||
                 n->pitch.alter != score.effective_key(sel.staff_idx, sel.measure_idx).default_alter(n->pitch.step));
}

void EditorState::set_selected_duration(DurationBase base)
{
    if (apply_to_multi_selection(
            [&]
            {
                set_selected_duration(base);
            }))
    {
        return;
    }
    input_duration.base = base;
    Event* ev = selected_event();
    if (!ev)
    {
        return;
    }
    push_undo();
    ev->duration.base = base;
    ev->is_whole_measure_rest = false;
    commit_visual_edit();
}

void EditorState::toggle_selected_dot()
{
    if (has_multi_selection() && batch_depth_ == 0)
    {
        const Selection first = multi_sel.front();
        const int dots =
            (score.staves[first.staff_idx].measures[first.measure_idx].events[first.event_idx].duration.dots + 1) % 3;
        apply_to_multi_selection(
            [&]
            {
                push_undo();
                selected_event()->duration.dots = dots;
                commit_visual_edit();
            });
        input_duration.dots = dots;
        return;
    }
    Event* ev = selected_event();
    if (!ev)
    {
        input_duration.dots = (input_duration.dots + 1) % 3;
        return;
    }
    push_undo();
    ev->duration.dots = (ev->duration.dots + 1) % 3;
    input_duration.dots = ev->duration.dots;
    commit_visual_edit();
}

bool EditorState::toggle_selected_tie()
{
    Note* n = selected_note();
    if (!n)
    {
        return true;
    }
    if (!n->tie_start)
    {
        const Staff& staff = score.staves[sel.staff_idx];
        if (const auto next = neighbor_note(staff, {sel.measure_idx, sel.event_idx}, +1))
        {
            const auto& notes = staff.measures[next->measure].events[next->event].notes;
            if (std::none_of(notes.begin(), notes.end(),
                             [&](const Note& other)
                             {
                                 return other.pitch == n->pitch;
                             }))
            {
                return false;
            }
        }
    }
    push_undo();
    n->tie_start = !n->tie_start;
    commit_visual_edit();
    return true;
}

bool EditorState::selected_event_in_slur() const
{
    return sel.valid && sel.staff_idx < score.staves.size() &&
           slur_over(score.staves[sel.staff_idx], {sel.measure_idx, sel.event_idx}).has_value();
}

void EditorState::toggle_selected_slur()
{
    if (has_multi_selection())
    {
        // One slur per staff, from its first to its last selected note.
        std::map<size_t, SlurSpan> ranges;
        for (const Selection& s : multi_sel) // in score order
        {
            const EventPos pos{s.measure_idx, s.event_idx};
            if (!event_at(score.staves[s.staff_idx], pos).is_rest)
            {
                ranges.try_emplace(s.staff_idx, SlurSpan{pos, pos}).first->second.end = pos;
            }
        }
        std::erase_if(ranges,
                      [](const auto& entry)
                      {
                          return entry.second.start == entry.second.end;
                      });
        if (ranges.empty())
        {
            return;
        }
        auto already_there = [&](const auto& entry)
        {
            const auto slurs = find_slurs(score.staves[entry.first]);
            return std::any_of(slurs.begin(), slurs.end(),
                               [&](const SlurSpan& span)
                               {
                                   return span.start == entry.second.start && span.end == entry.second.end;
                               });
        };
        const bool remove = std::all_of(ranges.begin(), ranges.end(), already_there);
        push_undo();
        for (const auto& [staff_idx, range] : ranges)
        {
            if (remove)
            {
                remove_slur(score.staves[staff_idx], range);
            }
            else
            {
                add_slur(score.staves[staff_idx], range.start, range.end);
            }
        }
        commit_visual_edit();
        return;
    }

    const Event* ev = selected_event();
    if (!ev || ev->is_rest)
    {
        return;
    }
    Staff& staff = score.staves[sel.staff_idx];
    const EventPos pos{sel.measure_idx, sel.event_idx};
    if (const auto span = slur_over(staff, pos))
    {
        push_undo();
        remove_slur(staff, *span);
        commit_visual_edit();
    }
    else if (const auto next = neighbor_note(staff, pos, +1))
    {
        push_undo();
        add_slur(staff, pos, *next);
        commit_visual_edit();
    }
}

void EditorState::move_selected_slur_end(int direction)
{
    if (!selected_event_in_slur())
    {
        return;
    }
    Staff& staff = score.staves[sel.staff_idx];
    const EventPos pos{sel.measure_idx, sel.event_idx};
    const SlurSpan span = *slur_over(staff, pos);
    const auto end = neighbor_note(staff, span.end, direction);
    // At least two notes long, and never into the slur that follows.
    if (!end || *end <= span.start || (direction > 0 && event_at(staff, span.end).slur_start))
    {
        return;
    }
    push_undo();
    remove_slur(staff, span);
    add_slur(staff, span.start, *end);
    if (*end < pos)
    {
        sel.measure_idx = end->measure; // keep the shortened slur selected
        sel.event_idx = end->event;
        sel.note_idx = 0;
    }
    commit_visual_edit();
}

void EditorState::toggle_selected_triplet()
{
    Event* ev = selected_event();
    if (!ev)
    {
        input_triplet = !input_triplet;
        return;
    }
    push_undo();
    auto& m = score.staves[sel.staff_idx].measures[sel.measure_idx];
    if (ev->tuplet.active())
    {
        const int tid = ev->tuplet.group_id;
        for (auto& e : m.events)
        {
            if (e.tuplet.group_id == tid)
            {
                e.tuplet = {};
            }
        }
    }
    else
    {
        // Wrap this event and up to 2 following events into a 3:2 triplet!
        const int tid = score.next_tuplet_id++;
        const size_t count = std::min<size_t>(3, m.events.size() - sel.event_idx);
        for (size_t k = 0; k < count; ++k)
        {
            m.events[sel.event_idx + k].tuplet = TupletSpec{3, 2, tid};
        }
    }
    commit_visual_edit();
}

void EditorState::toggle_selected_articulation(uint8_t flag)
{
    if (has_multi_selection() && batch_depth_ == 0)
    {
        bool all_have = true;
        for (const auto& t : multi_sel)
        {
            const Event& e = score.staves[t.staff_idx].measures[t.measure_idx].events[t.event_idx];
            all_have = all_have && (e.is_rest || (e.articulations & flag));
        }
        apply_to_multi_selection(
            [&]
            {
                Event* e = selected_event();
                if (e->is_rest)
                {
                    return;
                }
                push_undo();
                e->articulations = all_have ? (e->articulations & ~flag) : (e->articulations | flag);
                commit_visual_edit();
            });
        return;
    }
    Event* ev = selected_event();
    if (!ev || ev->is_rest)
    {
        return;
    }
    push_undo();
    ev->articulations ^= flag;
    commit_visual_edit();
}

void EditorState::set_selected_dynamic(Dynamic dyn)
{
    if (has_multi_selection() && batch_depth_ == 0)
    {
        sel = multi_sel.front(); // a dynamic marks where a level starts: put it on the first event
    }
    Event* ev = selected_event();
    if (!ev)
    {
        return;
    }
    push_undo();
    ev->dynamic = (ev->dynamic == dyn) ? Dynamic::None : dyn;
    commit_visual_edit();
}

void EditorState::delete_selected()
{
    if (apply_to_multi_selection(
            [&]
            {
                delete_selected();
            }))
    {
        multi_sel.clear(); // indices are stale after deleting
        return;
    }
    Event* ev = selected_event();
    if (!ev)
    {
        return;
    }
    push_undo();
    auto& m = score.staves[sel.staff_idx].measures[sel.measure_idx];
    m.events.erase(m.events.begin() + static_cast<ptrdiff_t>(sel.event_idx));
    if (m.events.empty())
    {
        Event r;
        r.is_rest = true;
        r.is_whole_measure_rest = true;
        r.duration.base = DurationBase::Whole;
        m.events.push_back(r);
    }
    sel.event_idx = std::min(sel.event_idx, m.events.size() - 1);
    sel.note_idx = 0;
    commit_visual_edit();
}

void EditorState::add_measure(bool after_selected)
{
    multi_sel.clear(); // indices would be stale
    push_undo();
    const size_t target_idx =
        (after_selected && sel.valid) ? (sel.measure_idx + 1) : static_cast<size_t>(score.measure_count());
    for (auto& st : score.staves)
    {
        // Clear final barline on previous last measure if appending
        if (!st.measures.empty() && target_idx >= st.measures.size() &&
            st.measures.back().end_barline == Barline::Final)
        {
            st.measures.back().end_barline = Barline::Normal;
        }
        Measure m;
        Event r;
        r.is_rest = true;
        r.is_whole_measure_rest = true;
        r.duration.base = DurationBase::Whole;
        m.events.push_back(r);
        const size_t idx = std::min(target_idx, st.measures.size());
        st.measures.insert(st.measures.begin() + static_cast<ptrdiff_t>(idx), std::move(m));
        if (!st.measures.empty())
        {
            st.measures.back().end_barline = Barline::Final;
        }
    }
    sel = {true, sel.valid ? sel.staff_idx : 0, std::min(target_idx, score.staves[0].measures.size() - 1), 0, 0};
    commit_visual_edit();
}

void EditorState::delete_selected_measure()
{
    multi_sel.clear(); // indices would be stale
    if (!sel.valid || score.measure_count() <= 1)
    {
        return;
    }
    push_undo();
    for (auto& st : score.staves)
    {
        if (sel.measure_idx < st.measures.size() && st.measures.size() > 1)
        {
            st.measures.erase(st.measures.begin() + static_cast<ptrdiff_t>(sel.measure_idx));
        }
    }
    clamp_selection();
    commit_visual_edit();
}

void EditorState::add_staff(Clef clef)
{
    multi_sel.clear(); // indices would be stale
    push_undo();
    Staff st;
    st.clef = clef;
    st.name = (clef == Clef::Bass) ? "Left Hand" : ("Staff " + std::to_string(score.staves.size() + 1));
    st.instrument = score.default_instrument;
    const int n = std::max(1, score.measure_count());
    for (int i = 0; i < n; ++i)
    {
        Measure m;
        Event r;
        r.is_rest = true;
        r.is_whole_measure_rest = true;
        r.duration.base = DurationBase::Whole;
        m.events.push_back(r);
        if (i + 1 == n)
        {
            m.end_barline = Barline::Final;
        }
        st.measures.push_back(std::move(m));
    }
    score.staves.push_back(std::move(st));
    commit_visual_edit();
}

void EditorState::remove_staff(size_t staff_idx)
{
    multi_sel.clear(); // indices would be stale
    if (score.staves.size() <= 1 || staff_idx >= score.staves.size())
    {
        return;
    }
    push_undo();
    score.staves.erase(score.staves.begin() + static_cast<ptrdiff_t>(staff_idx));
    clamp_selection();
    commit_visual_edit();
}

} // namespace takt::ui
