// Random edit sequences on the editor model. Every example (plus a heavily commented document) is
// edited with seeded random actions the UI can trigger; after every step the source text must
// parse, describe exactly the edited score and still contain every original comment. Undoing all
// steps must restore the original text byte for byte, and redoing them must replay the edits.
//
// A failure prints the document, seed and step; replay one case with `app_tests random_edit`.

#include "editor_state.hpp"
#include "test_support.hpp"

#include <array>
#include <random>
#include <string>
#include <vector>

namespace
{

using namespace takt;
using takt::test::check;

const char* const kCommentedSource = "// Arrangement notes\n"
                                     "title:    Comment Test  // working title\n"
                                     "composer: Someone\n"
                                     "time:     4/4\n"
                                     "\n"
                                     "staff: Upper (clef: treble)  // melody\n"
                                     "// Melody line\n"
                                     "| C4/4 \"la\" D4/4 E4/4 F4/4 | G4/1 |  // phrase A\n"
                                     "// phrase B below\n"
                                     "| A4/4 B4/4 C5/4 D5/4 | 3{C5/8 B4/8 A4/8} G4/4 r/2 |]\n"
                                     "\n"
                                     "staff: Lower (clef: bass)\n"
                                     "| C3/1 | G2/1 |  // bass A\n"
                                     "| F2/1 | [C3 E3 G3]/1 |]  // end\n";

// Every "// ..." comment of the text, trimmed.
std::vector<std::string> comments_of(const std::string& text)
{
    std::vector<std::string> out;
    for (size_t pos = text.find("//"); pos != std::string::npos; pos = text.find("//", pos + 2))
    {
        out.push_back(text.substr(pos, text.find('\n', pos) - pos));
        pos = text.find('\n', pos);
        if (pos == std::string::npos)
        {
            break;
        }
    }
    return out;
}

class RandomEditor
{
  public:
    RandomEditor(ui::EditorState& ed, unsigned seed) : ed_(ed), rng_(seed)
    {
    }
    double clock_ = 0.0; // simulated time for grouping keystrokes into undo steps

    // Performs one random action; returns a short description for failure messages.
    std::string step()
    {
        select_random_event();
        clock_ += pick(0, 3) == 0 ? 2.0 : 0.3; // keystrokes close together or after a pause
        switch (pick(0, 26))
        {
        case 0:
        case 1:
            ed_.transpose_selected_diatonic(pick(0, 1) ? pick(1, 3) : -pick(1, 3));
            return "transpose diatonic";
        case 2:
            ed_.transpose_selected_chromatic(pick(0, 1) ? 1 : -1);
            return "transpose chromatic";
        case 3:
            ed_.set_selected_accidental(pick(-2, 2), pick(0, 4) == 0);
            return "accidental";
        case 4:
            ed_.set_selected_duration(kBases[static_cast<size_t>(pick(0, 5))]);
            return "duration";
        case 5:
            ed_.toggle_selected_dot();
            return "dot";
        case 6:
            ed_.toggle_selected_tie();
            return "tie";
        case 7:
            ed_.toggle_selected_slur();
            return "slur";
        case 8:
            ed_.toggle_selected_triplet();
            return "triplet";
        case 9:
            ed_.toggle_selected_articulation(static_cast<uint8_t>(1 << pick(0, 3)));
            return "articulation";
        case 10:
            ed_.set_selected_dynamic(static_cast<Dynamic>(pick(0, 6)));
            return "dynamic";
        case 11:
            ed_.delete_selected();
            return "delete event";
        case 12:
            ed_.add_measure(pick(0, 1) == 1);
            return "add measure";
        case 13:
            if (ed_.score.measure_count() > 1)
            {
                ed_.delete_selected_measure();
            }
            return "delete measure";
        case 14:
            insert_random_event();
            return "insert event";
        case 15:
            ed_.add_pitch_to_selected_chord(Pitch::from_diatonic(pick(20, 40)));
            return "stack chord note";
        case 16:
            ed_.remove_selected_note_from_chord();
            return "remove chord note";
        case 17:
            if (Event* ev = ed_.selected_event(); ev && !ev->is_rest)
            {
                ed_.push_undo();
                ev->lyric = pick(0, 2) == 0 ? "" : kLyrics[static_cast<size_t>(pick(0, 3))];
                ed_.commit_visual_edit();
            }
            return "lyric";
        case 18:
            select_random_multi();
            ed_.transpose_selected_diatonic(pick(0, 1) ? 1 : -1);
            return "batch transpose";
        case 19:
            select_random_multi();
            if (pick(0, 1))
            {
                ed_.set_selected_duration(kBases[static_cast<size_t>(pick(1, 4))]);
                return "batch duration";
            }
            ed_.delete_selected();
            return "batch delete";
        case 20:
            ed_.undo();
            return "undo";
        case 21:
            type_spaces();
            return "typing";
        case 22:
            ed_.format_source(clock_);
            return "format";
        case 23:
            ed_.move_selected_slur_end(pick(0, 1) ? 1 : -1);
            return "move slur end";
        case 24:
            select_random_multi();
            ed_.toggle_selected_slur();
            return "slur selection";
        case 25:
            ed_.clear_selected_accidental();
            return "clear accidental";
        default:
            ed_.redo();
            return "redo";
        }
    }

  private:
    static constexpr std::array<DurationBase, 6> kBases = {DurationBase::Whole,     DurationBase::Half,
                                                           DurationBase::Quarter,   DurationBase::Eighth,
                                                           DurationBase::Sixteenth, DurationBase::ThirtySecond};
    static constexpr std::array<const char*, 4> kLyrics = {"la", "Grü-", "\"hey\"", "end"};

    ui::EditorState& ed_;
    std::mt19937 rng_;

    int pick(int lo, int hi)
    {
        return std::uniform_int_distribution<int>(lo, hi)(rng_);
    }

    // A random existing (staff, measure, event); measure-level actions may get an empty measure.
    ui::Selection random_position()
    {
        ui::Selection s;
        s.valid = true;
        s.staff_idx = static_cast<size_t>(pick(0, static_cast<int>(ed_.score.staves.size()) - 1));
        const auto& measures = ed_.score.staves[s.staff_idx].measures;
        s.measure_idx = static_cast<size_t>(pick(0, static_cast<int>(measures.size()) - 1));
        const auto& events = measures[s.measure_idx].events;
        s.event_idx = events.empty() ? 0 : static_cast<size_t>(pick(0, static_cast<int>(events.size()) - 1));
        const size_t notes = events.empty() ? 0 : events[s.event_idx].notes.size();
        s.note_idx = notes == 0 ? 0 : static_cast<size_t>(pick(0, static_cast<int>(notes) - 1));
        return s;
    }

    void select_random_event()
    {
        ed_.clear_multi_selection();
        ed_.sel = random_position();
    }

    // Types a few spaces after a random barline in the Source panel (keeps the text valid).
    void type_spaces()
    {
        const std::string& text = ed_.takt_source;
        std::vector<size_t> bars;
        for (size_t pos = text.find('|'); pos != std::string::npos; pos = text.find('|', pos + 1))
        {
            const size_t comment = text.rfind("//", pos);
            const size_t line_start = text.rfind('\n', pos);
            const bool own_barline = pos + 1 < text.size() && text[pos + 1] == ' '; // not inside "|]" or "|:"
            if (own_barline &&
                (comment == std::string::npos || (line_start != std::string::npos && comment < line_start)))
            {
                bars.push_back(pos + 1); // not inside a comment
            }
        }
        if (bars.empty())
        {
            return;
        }
        const size_t at = bars[static_cast<size_t>(pick(0, static_cast<int>(bars.size()) - 1))];
        for (int i = pick(1, 3); i > 0; --i)
        {
            const std::string before = ed_.takt_source;
            ed_.takt_source.insert(at, " ");
            ed_.record_source_typing(before, clock_);
            ed_.apply_source_edit();
            clock_ += 0.1;
        }
    }

    void select_random_multi()
    {
        ed_.clear_multi_selection();
        for (int i = pick(2, 5); i > 0; --i)
        {
            const ui::Selection s = random_position();
            if (!ed_.score.staves[s.staff_idx].measures[s.measure_idx].events.empty())
            {
                ed_.add_to_multi_selection(s.staff_idx, s.measure_idx, s.event_idx);
            }
        }
        ed_.sort_multi_selection();
    }

    void insert_random_event()
    {
        const ui::Selection s = random_position();
        const size_t events = ed_.score.staves[s.staff_idx].measures[s.measure_idx].events.size();
        const bool stack = events > 0 && pick(0, 3) == 0;
        ed_.insert_event_at(s.staff_idx, s.measure_idx, stack ? s.event_idx : static_cast<size_t>(pick(0, int(events))),
                            Pitch::from_diatonic(pick(20, 40)), !stack && pick(0, 4) == 0, stack);
    }
};

// Runs one seeded edit sequence on `original`; returns false after the first failed invariant.
bool run_sequence(const std::string& doc_name, const std::string& original, unsigned seed, int steps)
{
    ui::EditorState ed; // synth stays null: preview notes are skipped
    const ParseResult parsed = parse_takt(original);
    check(parsed.ok, doc_name + " parses");
    ed.open_source(original, parsed);
    const std::vector<std::string> comments = comments_of(original);

    RandomEditor editor(ed, seed);
    for (int i = 1; i <= steps; ++i)
    {
        const std::string action = editor.step();
        const std::string where =
            doc_name + " seed " + std::to_string(seed) + " step " + std::to_string(i) + " (" + action + ")";

        const ParseResult reparsed = parse_takt(ed.takt_source);
        if (!reparsed.ok)
        {
            check(false, where + ": source no longer parses: " + reparsed.errors[0].message + "\n" + ed.takt_source);
            return false;
        }
        if (const std::string model = serialize_takt(ed.score), text = serialize_takt(reparsed.score); model != text)
        {
            check(false, where + ": source text does not describe the edited score (edited score vs. reparsed text):" +
                             takt::test::first_difference(model, text));
            return false;
        }
        for (const auto& comment : comments)
        {
            if (ed.takt_source.find(comment) == std::string::npos)
            {
                check(false, where + ": lost comment \"" + comment + "\"\n" + ed.takt_source);
                return false;
            }
        }
    }

    const std::string edited = ed.takt_source;
    int undone = 0;
    while (ed.undo())
    {
        ++undone;
    }
    if (ed.takt_source != original)
    {
        check(false, doc_name + " seed " + std::to_string(seed) + ": undoing everything does not restore the file\n" +
                         ed.takt_source);
        return false;
    }
    // Redo exactly what was undone: a sequence ending in "undo" leaves later steps on the redo stack.
    for (int i = 0; i < undone; ++i)
    {
        ed.redo();
    }
    if (ed.takt_source != edited)
    {
        check(false, doc_name + " seed " + std::to_string(seed) + ": redoing everything does not restore the edits");
        return false;
    }
    return true;
}

} // namespace

TAKT_TEST(random_edit_sequences)
{
    std::string crlf; // Windows line endings: edits must keep them (the examples are CRLF on Windows CI)
    for (const char c : std::string(kCommentedSource))
    {
        crlf += c == '\n' ? std::string("\r\n") : std::string(1, c);
    }
    std::vector<std::pair<std::string, std::string>> docs = {{"commented document", kCommentedSource},
                                                             {"commented document (CRLF)", crlf}};
    for (const auto& path : takt::test::files_with_extension(takt::test::source_dir() / "examples", ".takt"))
    {
        docs.emplace_back(path.filename().string(), takt::test::read_file(path));
    }
    check(docs.size() > 1, "examples found");

    const unsigned seeds = static_cast<unsigned>(takt::test::iterations(25));
    constexpr int kSteps = 60; // below the 100-step undo limit, so undo can reach the original
    for (const auto& [name, text] : docs)
    {
        for (unsigned seed = 1; seed <= seeds; ++seed)
        {
            if (!run_sequence(name, text, seed, kSteps))
            {
                break; // one report per document is enough
            }
        }
    }
}
