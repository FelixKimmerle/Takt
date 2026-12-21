// Tests for the desktop editor's document model (EditorState) that need no window: visual edits
// must keep the comments and layout of the .takt source, and undo/redo must restore it exactly.

#include "editor_state.hpp"
#include "test_support.hpp"

#include <string>

namespace
{

using takt::test::check;

bool contains(const std::string& text, const char* needle)
{
    return text.find(needle) != std::string::npos;
}

const char* const kSource = "// Arrangement notes\n"
                            "title: Comment Test  // working title\n"
                            "time:  4/4\n"
                            "\n"
                            "// Melody line\n"
                            "| C4/4 \"la\" D4/4 E4/4 F4/4 | G4/1 |  // phrase A\n"
                            "// phrase B below\n"
                            "| A4/4 B4/4 C5/4 D5/4 | C5/1 |]\n";

bool keeps_all_comments(const std::string& text)
{
    return contains(text, "// Arrangement notes") && contains(text, "// working title") &&
           contains(text, "// Melody line") && contains(text, "// phrase A") && contains(text, "// phrase B below");
}

void select_event(takt::ui::EditorState& ed, size_t measure, size_t event)
{
    ed.sel = {};
    ed.sel.valid = true;
    ed.sel.staff_idx = 0;
    ed.sel.measure_idx = measure;
    ed.sel.event_idx = event;
    ed.sel.note_idx = 0;
}

} // namespace

TAKT_TEST(visual_edits_keep_source_layout)
{
    using namespace takt;
    ui::EditorState ed; // synth stays null: preview notes are skipped
    ed.open_source(kSource, parse_takt(kSource));
    check(ed.takt_source == kSource, "Opening keeps the file text verbatim");

    // Transpose one note the way the keyboard shortcut does.
    select_event(ed, 0, 1);
    ed.transpose_selected_diatonic(1);
    check(keeps_all_comments(ed.takt_source), "Visual transpose keeps comments");
    check(contains(ed.takt_source, "| C4/4 \"la\" E4/4 E4/4 F4/4 | G4/1 |  // phrase A"),
          "Visual transpose rewrites only the edited note");

    // More edits: lyric, measure insert, measure delete, title.
    ed.push_undo();
    ed.selected_event()->lyric = "lo";
    ed.commit_visual_edit();
    select_event(ed, 1, 0);
    ed.add_measure(true);
    select_event(ed, 3, 0);
    ed.delete_selected_measure();
    ed.push_undo();
    ed.score.title = "Renamed";
    ed.commit_visual_edit();
    check(keeps_all_comments(ed.takt_source), "Chained visual edits keep comments");
    check(contains(ed.takt_source, "title: Renamed  // working title"), "Title edit keeps its trailing comment");
    {
        const ParseResult reparsed = parse_takt(ed.takt_source);
        check(reparsed.ok && serialize_takt(reparsed.score) == serialize_takt(ed.score),
              "Source text always describes the edited score");
    }

    // Undo everything: the original text comes back byte for byte; redo replays it.
    const std::string edited_text = ed.takt_source;
    int undo_steps = 0;
    while (ed.undo())
    {
        ++undo_steps;
    }
    check(undo_steps >= 4, "Each visual edit recorded an undo step");
    check(ed.takt_source == kSource, "Undo restores the original source exactly");
    while (ed.redo())
    {
    }
    check(ed.takt_source == edited_text, "Redo restores the edited source exactly");

    // Source edits followed by a visual edit: the visual edit builds on the typed text.
    ed.takt_source += "// typed in the source panel\n";
    ed.apply_source_edit();
    select_event(ed, 0, 0);
    ed.transpose_selected_diatonic(-1);
    check(contains(ed.takt_source, "// typed in the source panel"), "Visual edit keeps freshly typed comments");
}

TAKT_TEST(multi_selection_batch_edits)
{
    using namespace takt;
    ui::EditorState ed;
    ed.open_source(kSource, parse_takt(kSource));

    // One batch transpose moves every selected note and is a single undo step.
    for (size_t e = 0; e < 3; ++e)
    {
        select_event(ed, 0, e);
        ed.multi_sel.push_back(ed.sel);
    }
    ed.transpose_selected_diatonic(1);
    check(contains(ed.takt_source, "| D4/4 \"la\" E4/4 F4/4 F4/4 | G4/1 |  // phrase A"),
          "Batch transpose moves all selected notes and only those");
    check(keeps_all_comments(ed.takt_source), "Batch transpose keeps comments");
    check(ed.undo() && ed.takt_source == kSource, "Batch transpose is one undo step");
    check(!ed.undo(), "Batch transpose pushed exactly one undo step");

    // Batch delete turns the selected notes into rests and clears the selection.
    for (size_t e = 1; e < 3; ++e)
    {
        select_event(ed, 0, e);
        ed.multi_sel.push_back(ed.sel);
    }
    ed.delete_selected();
    check(parse_takt(ed.takt_source).ok, "Batch delete leaves valid source");
    check(!ed.has_multi_selection(), "Batch delete clears the multi-selection");
    check(ed.undo() && ed.takt_source == kSource, "Batch delete undoes in one step");

    // Ctrl+Click bookkeeping: seeded by the single selection, toggles, stays sorted.
    ed.clear_multi_selection();
    select_event(ed, 1, 0);
    ed.toggle_multi_selection(0, 0, 2);
    check(ed.multi_sel.size() == 2 && ed.sel.measure_idx == 0 && ed.sel.event_idx == 2,
          "Ctrl+Click adds to the current selection and keeps score order");
    ed.toggle_multi_selection(0, 0, 2);
    check(ed.multi_sel.size() == 1 && !ed.has_multi_selection(), "Ctrl+Click again removes the event");
}

namespace
{

// Simulates one keystroke in the Source panel the way draw_source_panel() handles it.
void type_in_source(takt::ui::EditorState& ed, const std::string& new_text, double now_sec)
{
    const std::string before = ed.takt_source;
    ed.takt_source = new_text;
    ed.record_source_typing(before, now_sec);
    ed.apply_source_edit();
}

} // namespace

TAKT_TEST(format_is_one_undo_step)
{
    using namespace takt;
    const std::string messy = "// keep me\ntitle:Format Undo\n\n|C4/4   D4/4 E4/4 F4/4|  // bar one\n";
    ui::EditorState ed;
    ed.open_source(messy, parse_takt(messy));

    // A real edit before formatting (visual edits format on their own, so type something).
    const std::string edited = messy + "|G4/1   |]\n";
    type_in_source(ed, edited, 0.0);
    check(ed.undo_stack.size() == 1, "typing is one step");

    ed.format_source(5.0);
    const std::string formatted = ed.takt_source;
    check(formatted != edited && contains(formatted, "// bar one"), "format changed the text and kept comments");
    check(ed.undo_stack.size() == 2, "format is one step");

    ed.format_source(6.0); // already formatted: no step, so undo skips straight past it
    check(ed.undo_stack.size() == 2, "formatting formatted text adds no step");

    check(ed.undo() && ed.takt_source == edited, "undo restores the unformatted text exactly");
    check(ed.undo() && ed.takt_source == messy, "second undo restores the original");
    check(!ed.undo(), "nothing left to undo");
    check(ed.redo() && ed.takt_source == edited, "redo the typing");
    check(ed.redo() && ed.takt_source == formatted, "redo the format");
    check(!ed.redo(), "nothing left to redo");
}

TAKT_TEST(source_typing_undo_steps)
{
    using namespace takt;
    const std::string start = "title: Typing\n\n| C4/4 D4/4 E4/4 F4/4 |\n";
    ui::EditorState ed;
    ed.open_source(start, parse_takt(start));

    // Quick keystrokes form one step, even through invalid intermediate text ("| G" is no note yet).
    type_in_source(ed, start + "| G", 0.0);
    type_in_source(ed, start + "| G4", 0.2);
    type_in_source(ed, start + "| G4/1 |", 0.5);
    check(ed.undo_stack.size() == 1, "keystrokes within a second are one step");
    check(ed.score.measure_count() == 2, "the score follows the valid text");

    // A pause starts a new step; so does the keystroke after a new line.
    type_in_source(ed, start + "| G4/1 |]", 3.0);
    type_in_source(ed, start + "| G4/1 |]\n", 3.1);
    type_in_source(ed, start + "| G4/1 |]\n//", 3.2);
    check(ed.undo_stack.size() == 3, "pause and new line start new steps");

    // A visual edit in between is its own step.
    select_event(ed, 0, 0);
    ed.transpose_selected_diatonic(1);
    check(ed.undo_stack.size() == 4, "visual edit is a step");

    check(ed.undo() && contains(ed.takt_source, "| C4/4 D4/4") && contains(ed.takt_source, "//"), "undo visual");
    check(ed.undo() && ed.takt_source == start + "| G4/1 |]\n", "undo the comment");
    check(ed.undo() && ed.takt_source == start + "| G4/1 |", "undo the pause step");
    check(ed.undo() && ed.takt_source == start && ed.score.measure_count() == 1, "undo the first word");
    check(ed.source_errors.empty(), "restored valid text has no errors");

    check(ed.redo() && ed.redo() && ed.takt_source == start + "| G4/1 |]\n", "redo two steps");

    // Undo can land on invalid text: the errors come back, the score stays the last valid one.
    type_in_source(ed, start + "| G4/1 |]\n| X", 10.0);
    check(!ed.source_errors.empty(), "typing invalid text shows an error");
    type_in_source(ed, start + "| G4/1 |]\n| A4/1 |", 12.0);
    check(ed.undo() && ed.takt_source == start + "| G4/1 |]\n| X", "undo back to the invalid text");
    check(!ed.source_errors.empty() && ed.score.measure_count() == 2, "invalid text: errors, last valid score");

    // Replacing the text with itself (a reload where only the timestamp changed) records nothing.
    const size_t steps = ed.undo_stack.size();
    check(!ed.replace_source_text(ed.takt_source) && ed.undo_stack.size() == steps, "no-op replace adds no step");
}

TAKT_TEST(field_edits_are_one_undo_step)
{
    using namespace takt;
    ui::EditorState ed;
    ed.open_source(kSource, parse_takt(kSource));

    // Clicking into a field without typing records nothing.
    ed.begin_continuous_edit();
    check(ed.undo_stack.empty(), "activation alone adds no step");

    // Typing a title letter by letter (each keystroke edits the score) is one step.
    ed.begin_continuous_edit();
    for (const char* title : {"N", "Ne", "New"})
    {
        ed.score.title = title;
        ed.commit_continuous_edit();
    }
    check(ed.undo_stack.size() == 1 && contains(ed.takt_source, "title: New"), "title typing is one step");

    // The next field interaction is a step of its own.
    ed.begin_continuous_edit();
    ed.score.tempo_bpm = 90;
    ed.commit_continuous_edit();
    check(ed.undo_stack.size() == 2, "tempo drag is its own step");

    check(ed.undo() && ed.score.tempo_bpm != 90 && ed.score.title == "New", "undo the tempo only");
    check(ed.undo() && ed.takt_source == kSource, "undo the title: original text");
}

TAKT_TEST(visual_edits_keep_crlf_line_endings)
{
    using namespace takt;
    // Windows checkouts and editors write CRLF; a visual edit must not mix in bare LF lines.
    std::string crlf;
    for (const char c : std::string(kSource))
    {
        crlf += c == '\n' ? std::string("\r\n") : std::string(1, c);
    }
    ui::EditorState ed;
    ed.open_source(crlf, parse_takt(crlf));
    select_event(ed, 0, 1);
    ed.set_selected_accidental(1);
    ed.transpose_selected_diatonic(1);

    size_t lf = 0;
    size_t crlf_count = 0;
    for (size_t i = 0; i < ed.takt_source.size(); ++i)
    {
        if (ed.takt_source[i] == '\n')
        {
            ++lf;
            crlf_count += i > 0 && ed.takt_source[i - 1] == '\r';
        }
    }
    check(lf > 0 && lf == crlf_count, "every line still ends in CRLF:\n" + ed.takt_source);
    check(keeps_all_comments(ed.takt_source), "comments kept");
    check(ed.undo() && ed.undo() && ed.takt_source == crlf, "undo restores the CRLF text exactly");
}

namespace
{

// Opens a source and returns its music lines after `edit`, without the header.
template <typename Edit> std::string edited_music(const std::string& music, Edit edit)
{
    const std::string source = "key: G\n\n" + music + "\n";
    takt::ui::EditorState ed;
    ed.open_source(source, takt::parse_takt(source));
    edit(ed);
    check(takt::parse_takt(ed.takt_source).ok, "still valid:\n" + ed.takt_source);
    const size_t bar = ed.takt_source.find('|');
    return ed.takt_source.substr(bar, ed.takt_source.find_last_not_of('\n') + 1 - bar);
}

void check_music(const std::string& got, const std::string& want)
{
    check(got == want, "want " + want + "\n got " + got);
}

} // namespace

TAKT_TEST(accidentals_can_be_removed)
{
    using takt::ui::EditorState;
    check_music(edited_music("| C#4/4 D4/4 E4/4 F=4/4 |]",
                             [](EditorState& ed)
                             {
                                 select_event(ed, 0, 0);
                                 check(ed.selected_note_has_accidental(), "C# is written with an accidental");
                                 ed.clear_selected_accidental();
                                 check(!ed.selected_note_has_accidental(), "C has none");
                                 select_event(ed, 0, 3);
                                 ed.clear_selected_accidental();
                                 check(ed.selected_note()->pitch.alter == 1, "F follows the key of G again");
                             }),
                "| C4/4 D4/4 E4/4 F4/4 |]");
    // Up and down a semitone leaves no natural sign behind.
    check_music(edited_music("| C4/4 D4/4 E4/4 F4/4 |]",
                             [](EditorState& ed)
                             {
                                 select_event(ed, 0, 0);
                                 ed.transpose_selected_chromatic(1);
                                 ed.transpose_selected_chromatic(-1);
                             }),
                "| C4/4 D4/4 E4/4 F4/4 |]");
}

TAKT_TEST(slur_end_can_be_moved)
{
    using takt::ui::EditorState;
    const std::string plain = "| C4/4 D4/4 E4/4 G4/4 | A4/4 r/4 B4/4 C5/4 |]";
    auto select_range = [](EditorState& ed, size_t m0, size_t e0, size_t m1, size_t e1)
    {
        ed.clear_multi_selection();
        ed.add_to_multi_selection(0, m0, e0);
        ed.add_to_multi_selection(0, m1, e1);
        ed.sort_multi_selection();
    };
    check_music(edited_music(plain,
                             [](EditorState& ed)
                             {
                                 select_event(ed, 0, 3); // last note of the bar: slurs across the barline
                                 ed.toggle_selected_slur();
                                 ed.move_selected_slur_end(1); // over the rest
                             }),
                "| C4/4 D4/4 E4/4 (G4/4 | A4/4 r/4 B4/4) C5/4 |]");
    check_music(edited_music(plain,
                             [&](EditorState& ed)
                             {
                                 select_range(ed, 0, 1, 1, 0);
                                 ed.toggle_selected_slur();
                                 ed.clear_multi_selection();
                                 select_event(ed, 1, 0);
                                 ed.move_selected_slur_end(-1);
                                 check(ed.sel.measure_idx == 0 && ed.sel.event_idx == 3, "selection stays in the slur");
                             }),
                "| C4/4 (D4/4 E4/4 G4/4) | A4/4 r/4 B4/4 C5/4 |]");
    // A new slur replaces the ones it overlaps but may start where another ends; the same selection
    // again removes it.
    check_music(edited_music("| (C4/4 D4/4) (E4/4 G4/4) | A4/4 r/4 B4/4 C5/4 |]",
                             [&](EditorState& ed)
                             {
                                 select_range(ed, 0, 1, 1, 0);
                                 ed.toggle_selected_slur();
                             }),
                "| (C4/4 (D4/4) E4/4 G4/4 | A4/4) r/4 B4/4 C5/4 |]");
    check_music(edited_music(plain,
                             [&](EditorState& ed)
                             {
                                 select_range(ed, 0, 0, 1, 3);
                                 ed.toggle_selected_slur();
                                 select_range(ed, 0, 0, 1, 3);
                                 ed.toggle_selected_slur();
                             }),
                plain);
    // From the middle of a slur the button removes all of it.
    check_music(edited_music("| (C4/4 D4/4 E4/4) G4/4 | A4/4 r/4 B4/4 C5/4 |]",
                             [](EditorState& ed)
                             {
                                 select_event(ed, 0, 1);
                                 ed.toggle_selected_slur();
                             }),
                plain);
}

TAKT_TEST(tie_needs_the_same_pitch)
{
    using takt::ui::EditorState;
    check_music(edited_music("| C4/4 D4/4 D4/2 |]",
                             [](EditorState& ed)
                             {
                                 select_event(ed, 0, 0);
                                 check(!ed.toggle_selected_tie(), "C to D is refused");
                                 select_event(ed, 0, 1);
                                 check(ed.toggle_selected_tie(), "D to D is a tie");
                                 select_event(ed, 0, 2);
                                 check(ed.toggle_selected_tie(), "the last note may wait for the next one");
                             }),
                "| C4/4 D4/4~ D4/2~ |]");
}
