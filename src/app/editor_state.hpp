#pragma once

#include "layout.hpp"
#include "score.hpp"
#include "synth.hpp"
#include "takt_format.hpp"
#include "takt_lang.hpp"
#include "theme.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace takt::ui
{

enum class EditorMode
{
    Visual = 0,
    SimpleSource = 1,
    Studio = 2
};

enum class EditTool
{
    Select = 0,
    InsertNote = 1,
    InsertChord = 2,
    InsertRest = 3
};

// Export formats in the order of the export dialog's format selector (EditorState::export_format_idx).
enum ExportFormat : int
{
    kExportPdf = 0,
    kExportSvg,
    kExportPng,
    kExportJpg,
    kExportMp3,
    kExportTakt,
    kExportFormatCount
};
inline constexpr const char* kExportFormatExts[kExportFormatCount] = {".pdf", ".svg", ".png", ".jpg", ".mp3", ".takt"};
// Format for a file extension such as ".png" (".jpeg" counts as JPG); -1 when unknown.
int export_format_for_extension(const std::string& ext);

struct Selection
{
    bool valid = false;
    size_t staff_idx = 0;
    size_t measure_idx = 0;
    size_t event_idx = 0;
    size_t note_idx = 0;
};

struct EditorState
{
    Score score;
    std::string takt_source;
    std::vector<ParseError> source_errors;
    AnalysisResult source_analysis;
    std::string current_file_path;
    bool watch_file = true;
    bool has_file_mtime = false;
    std::filesystem::file_time_type last_file_mtime{};

    // Source text that `score` was last parsed from or written to. Visual edits rewrite this text
    // (takt::update_takt_source) so comments and line layout survive.
    std::string last_valid_source;

    // Undo history stores the text too, so undo/redo restores comments and layout exactly.
    struct Snapshot
    {
        Score score;
        std::string source;
    };
    std::vector<Snapshot> undo_stack;
    std::vector<Snapshot> redo_stack;

    EditorMode mode = EditorMode::Visual;
    bool request_reset_dock = true;
    EditTool tool = EditTool::Select;
    ThemeMode theme = ThemeMode::Light;
    bool dark_paper = false;
    PaperSize paper_size = PaperSize::A4;
    bool vsync = true;
    bool power_save_idle = true;

    // Input palette settings
    Duration input_duration{DurationBase::Quarter, 0};
    int input_accidental = 99; // 99 = auto (follow key sig), -2..+2 = explicit
    bool input_triplet = false;

    Selection sel;
    bool focus_lyric_input = false;

    // Source (.takt) editor
    bool source_soft_wrap = true;      // wrap long lines in the Source panel
    bool source_text_replaced = false; // takt_source was replaced outside the editor widget this frame

    // Viewport state
    float zoom = 1.25f;
    bool layout_dirty = true;
    bool synth_dirty = true;
    bool textures_dirty = true;

    // Dragging a note vertically on the sheet. The pitch follows the mouse relative to where the
    // note was grabbed, and only once the mouse moved past a small threshold (so a plain click
    // never changes the note).
    bool dragging_note = false;
    bool drag_snapshot_taken = false;
    int drag_last_staff_pos = 0;
    int drag_start_staff_pos = 0;
    float drag_start_y_pt = 0.0f;

    // Rectangle (multi) selection: events, sorted by (staff, measure, event); note_idx unused.
    // While it holds more than one event, editing actions apply to all of them as one undo step.
    std::vector<Selection> multi_sel;
    // In-progress rubber-band drag on the sheet (page coordinates in points).
    bool rect_selecting = false;
    size_t rect_page = 0;
    float rect_x0_pt = 0.0f;
    float rect_y0_pt = 0.0f;

    // Playback restarts from here when Stop is pressed (where Play was last started).
    double play_start_beat = 0.0;

    // Toast notification
    std::string status_msg;
    double status_msg_until = 0.0;

    // Export modal settings
    std::string export_path = "score.pdf";
    int export_format_idx = kExportPdf; // ExportFormat
    float export_dpi = 220.0f;
    int export_jpg_quality = 92;
    int export_mp3_bitrate = 192;
    int export_mp3_sample_rate = 44100;
    bool export_transparent = false;
    bool export_stitch_pages = false;

    Synthesizer* synth = nullptr;

    void set_score(Score s, bool clear_history = true);
    void push_undo();
    bool undo();
    bool redo();

    void commit_visual_edit();
    // True when a rectangle selection with several events is active.
    bool has_multi_selection() const
    {
        return multi_sel.size() > 1;
    }
    void clear_multi_selection()
    {
        multi_sel.clear();
    }
    bool is_event_selected(size_t staff_idx, size_t measure_idx, size_t event_idx) const;
    // Adds or removes one event (Ctrl+Click); the current single selection seeds an empty set.
    void toggle_multi_selection(size_t staff_idx, size_t measure_idx, size_t event_idx);
    // Adds one event if not yet selected; call sort_multi_selection() once after adding a batch.
    void add_to_multi_selection(size_t staff_idx, size_t measure_idx, size_t event_idx);
    // Sorts multi_sel in score order and points sel at its first event.
    void sort_multi_selection();
    void apply_source_edit();
    // Replaces score and source together (no history entry).
    void set_document(Score s, std::string source);
    // Loads a document from its source text (keeps comments and formatting as written).
    void open_source(std::string text, ParseResult parsed);
    // Rewrites takt_source in canonical form (takt::format_takt_source); reports via the status line.
    void format_source(double now_sec);

    void set_status(std::string msg, double now_sec, double duration_s = 3.5);

    // Selection helpers
    Event* selected_event();
    Note* selected_note();
    void clamp_selection();
    void navigate_event(int delta);
    bool navigate_note_event(int delta);

    // Musical editing actions
    void insert_event_at(size_t staff_idx, size_t measure_idx, size_t insert_idx, const Pitch& pitch, bool is_rest,
                         bool stack_chord);
    void add_pitch_to_selected_chord(const Pitch& pitch);
    void remove_selected_note_from_chord();
    void transpose_selected_diatonic(int steps);
    void transpose_selected_chromatic(int semitones);
    void set_selected_staff_pos(int staff_pos, bool push_history);
    void set_selected_accidental(int alter, bool force_natural = false);
    void set_selected_duration(DurationBase base);
    void toggle_selected_dot();
    void toggle_selected_tie();
    void toggle_selected_slur();
    void toggle_selected_triplet();
    void toggle_selected_articulation(uint8_t flag);
    void set_selected_dynamic(Dynamic dyn);
    void delete_selected();

    void add_measure(bool after_selected = true);
    void delete_selected_measure();
    void add_staff(Clef clef);
    void remove_staff(size_t staff_idx);

    void preview_pitch(const Pitch& p, size_t staff_idx = 0);

  private:
    // Runs `op` for every event of the rectangle selection as one undoable edit (sel points at
    // each event in turn, in reverse order so deletions keep earlier indices valid). Returns false
    // when there is no multi-selection or a batch is already running, so the caller edits `sel`.
    template <typename Op> bool apply_to_multi_selection(Op op);
    int batch_depth_ = 0;
    bool batch_undo_pushed_ = false;
    bool batch_dirty_ = false;
};

} // namespace takt::ui
