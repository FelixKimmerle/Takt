// Tests for the desktop editor's document model (EditorState) that need no window: visual edits
// must keep the comments and layout of the .takt source, and undo/redo must restore it exactly.

#include "editor_state.hpp"

#include <cstdio>
#include <string>

namespace
{

int g_failed = 0;

void check(bool cond, const char* msg)
{
    if (!cond)
    {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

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

int main()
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

    if (g_failed == 0)
    {
        std::printf("All Takt editor tests passed!\n");
        return 0;
    }
    std::fprintf(stderr, "%d editor test(s) failed.\n", g_failed);
    return 1;
}
