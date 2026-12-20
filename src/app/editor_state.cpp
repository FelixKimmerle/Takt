#include "editor_state.hpp"

#include <algorithm>

namespace takt::ui
{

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
    }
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
    undo_stack.push_back(Snapshot{score, last_valid_source});
    if (undo_stack.size() > 100)
    {
        undo_stack.erase(undo_stack.begin());
    }
    redo_stack.clear();
}

bool EditorState::undo()
{
    if (undo_stack.empty())
    {
        return false;
    }
    redo_stack.push_back(Snapshot{score, last_valid_source});
    Snapshot snap = std::move(undo_stack.back());
    undo_stack.pop_back();
    set_document(std::move(snap.score), std::move(snap.source));
    return true;
}

bool EditorState::redo()
{
    if (redo_stack.empty())
    {
        return false;
    }
    undo_stack.push_back(Snapshot{score, last_valid_source});
    Snapshot snap = std::move(redo_stack.back());
    redo_stack.pop_back();
    set_document(std::move(snap.score), std::move(snap.source));
    return true;
}

void EditorState::commit_visual_edit()
{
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
    if (!result.changed)
    {
        set_status("Already formatted", now_sec);
        return;
    }
    takt_source = result.text;
    source_text_replaced = true;
    apply_source_edit();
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
    if (!synth)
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
    ev->sort_notes();
    for (size_t i = 0; i < ev->notes.size(); ++i)
    {
        if (ev->notes[i].pitch == pitch)
        {
            sel.note_idx = i;
            break;
        }
    }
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

void EditorState::transpose_selected_diatonic(int steps)
{
    Note* n = selected_note();
    if (!n)
    {
        return;
    }
    push_undo();
    const KeySignature ks = score.effective_key(sel.staff_idx, sel.measure_idx);
    Pitch np = Pitch::from_diatonic(std::clamp(n->pitch.diatonic_index() + steps, 14, 62));
    np.alter = ks.default_alter(np.step);
    n->pitch = np;
    selected_event()->sort_notes();
    for (size_t i = 0; i < selected_event()->notes.size(); ++i)
    {
        if (selected_event()->notes[i].pitch == np)
        {
            sel.note_idx = i;
            break;
        }
    }
    preview_pitch(np, sel.staff_idx);
    commit_visual_edit();
}

void EditorState::transpose_selected_chromatic(int semitones)
{
    Note* n = selected_note();
    if (!n)
    {
        return;
    }
    push_undo();
    const int new_alt = n->pitch.alter + semitones;
    if (new_alt >= -2 && new_alt <= 2)
    {
        n->pitch.alter = new_alt;
        n->pitch.force_accidental = (new_alt == 0);
    }
    else
    {
        const int target_midi = std::clamp(n->pitch.midi_note() + semitones, 21, 108);
        static constexpr Step kChromStep[12] = {Step::C, Step::C, Step::D, Step::D, Step::E, Step::F,
                                                Step::F, Step::G, Step::G, Step::A, Step::A, Step::B};
        static constexpr int kChromAlt[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
        const int oct = (target_midi / 12) - 1;
        const int pc = target_midi % 12;
        n->pitch.step = kChromStep[pc];
        n->pitch.octave = oct;
        n->pitch.alter = kChromAlt[pc];
    }
    preview_pitch(n->pitch, sel.staff_idx);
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
    selected_event()->sort_notes();
    for (size_t i = 0; i < selected_event()->notes.size(); ++i)
    {
        if (selected_event()->notes[i].pitch == np)
        {
            sel.note_idx = i;
            break;
        }
    }
    preview_pitch(np, sel.staff_idx);
    commit_visual_edit();
}

void EditorState::set_selected_accidental(int alter, bool force_natural)
{
    Note* n = selected_note();
    if (!n)
    {
        return;
    }
    push_undo();
    n->pitch.alter = std::clamp(alter, -2, 2);
    n->pitch.force_accidental = force_natural;
    preview_pitch(n->pitch, sel.staff_idx);
    commit_visual_edit();
}

void EditorState::set_selected_duration(DurationBase base)
{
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

void EditorState::toggle_selected_tie()
{
    Note* n = selected_note();
    if (!n)
    {
        return;
    }
    push_undo();
    n->tie_start = !n->tie_start;
    commit_visual_edit();
}

void EditorState::toggle_selected_slur()
{
    Event* ev = selected_event();
    if (!ev || ev->is_rest)
    {
        return;
    }
    push_undo();
    if (!ev->slur_start && !ev->slur_end)
    {
        ev->slur_start = true;
        // Automatically close slur on next event if available
        auto& m = score.staves[sel.staff_idx].measures[sel.measure_idx];
        if (sel.event_idx + 1 < m.events.size())
        {
            m.events[sel.event_idx + 1].slur_end = true;
        }
    }
    else
    {
        ev->slur_start = false;
        ev->slur_end = false;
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
