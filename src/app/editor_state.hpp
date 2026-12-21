#pragma once

#include "layout.hpp"
#include "score.hpp"
#include "synth.hpp"
#include "takt_format.hpp"
#include "takt_lang.hpp"
#include "theme.hpp"

#include <filesystem>
#include <optional>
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
    // Folder the file dialogs start in: where a file was last opened or saved. Session only.
    std::string dialog_dir;
    bool watch_file = true;
    bool has_file_mtime = false;
    std::filesystem::file_time_type last_file_mtime{};

    // Source text that `score` was last parsed from or written to. Visual edits rewrite this text
    // (takt::update_takt_source) so comments and line layout survive.
    std::string last_valid_source;

    // One undo history for everything: visual edits, typing in the Source panel, the formatter and
    // reloads from disk. Each step is a complete snapshot of the document, so undo/redo restores
    // the text exactly (comments, layout, even unfinished invalid text).
    struct Snapshot
    {
        Score score;
        std::string source;       // takt_source
        std::string valid_source; // last_valid_source
    };
    std::vector<Snapshot> undo_stack;
    std::vector<Snapshot> redo_stack;

    EditorMode mode = EditorMode::Visual;
    bool request_reset_dock = true;
    EditTool tool = EditTool::Select;
    ThemeMode theme = ThemeMode::Light;
    bool dark_paper = false;
    float ui_size = 1.0f;     // size of the whole interface on top of the monitor's scale (View menu)
    float max_ui_size = 2.5f; // largest ui_size that fits the screen (set by the App)
    PaperSize paper_size = PaperSize::A4;
    bool vsync = true;
    bool power_save_idle = true;

    // Input palette settings
    Duration input_duration{DurationBase::Quarter, 0};
    static constexpr int kNoAccidental = 99;
    int input_accidental = kNoAccidental; // for new notes: kNoAccidental follows the key, else -2..+2
    bool input_triplet = false;

    Selection sel;
    bool focus_lyric_input = false;

    // Source (.takt) editor
    bool source_soft_wrap = true;       // wrap long lines in the Source panel
    float source_font_px = kMonoFontPx; // font size of the Source panel (logical pixels)
    bool source_text_replaced = false;  // takt_source was replaced outside the editor widget this frame
    bool source_editor_focused = false; // the Source panel's text field has keyboard focus (last frame)
    int source_scroll_to_line = -1;     // 0-based line the Source panel scrolls into view next frame

    // Viewport state
    static constexpr float kMinZoom = 0.5f;
    static constexpr float kMaxZoom = 3.0f;
    static constexpr float kDefaultZoom = 1.25f;
    float zoom = kDefaultZoom;
    bool request_fit_width = false;
    // While playing, the sheet follows the playhead until the user scrolls it out of view; it
    // follows again once the playhead is visible, or after Play or a seek.
    bool follow_playhead = true;
    float follow_scroll_y = 0.0f; // expected scroll position; another one means the user scrolled
    // Screen position of each page's top-left corner as the sheet viewport drew it last frame;
    // a layout point (x, y) is at origin + (x, y) * zoom. Lets GUI tests click notes.
    std::vector<ImVec2> sheet_page_origins;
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
    // Records the current document as an undo step; call before changing it.
    void push_undo();
    // Text fields, drags and number inputs edit the score directly on every keystroke or mouse
    // move. Call begin_continuous_edit() when such a widget is activated and
    // commit_continuous_edit() whenever it changed the score: the whole interaction becomes one
    // undo step, recorded only if something actually changed.
    void begin_continuous_edit();
    void commit_continuous_edit();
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
    // Starts an unsaved document (new score or sample): no file path, default export name.
    void new_document(Score s);
    // Replaces score and source together (no history entry).
    void set_document(Score s, std::string source);
    // Loads a document from its source text (keeps comments and formatting as written).
    void open_source(std::string text, ParseResult parsed);
    // Rewrites takt_source in canonical form (takt::format_takt_source) as one undo step; reports via
    // the status line. Already formatted text adds no step.
    void format_source(double now_sec);
    // Replaces the whole source text as one undo step (formatter, reload from disk). Returns false
    // and records nothing when the text is unchanged.
    bool replace_source_text(std::string text);
    // Typing in the Source panel changed takt_source; `text_before` is the text before the change.
    // Keystrokes less than a second apart form one undo step; a new line starts the next one.
    void record_source_typing(const std::string& text_before, double now_sec);
    // Grows (steps > 0) or shrinks the Source panel font by `steps` pixels within 8..32;
    // 0 resets it to the default.
    void change_source_font_size(int steps);
    // Moves the UI size one preset up (> 0) or down (< 0) between 75 % and max_ui_size; 0 resets to
    // 100 %.
    void change_ui_size(int direction);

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
    // Removes a written accidental: the note follows the key signature again.
    void clear_selected_accidental();
    // True when the selected note is written with an accidental (it deviates from the key signature).
    bool selected_note_has_accidental();
    void set_selected_duration(DurationBase base);
    void toggle_selected_dot();
    // Ties the selected note to the next note, which must have the same pitch. Returns false, and
    // changes nothing, when it has another pitch.
    bool toggle_selected_tie();
    // Single selection: removes the slur over the note, or slurs it to the next note. Several
    // selected notes: slurs the first to the last one (or removes exactly that slur).
    void toggle_selected_slur();
    bool selected_event_in_slur() const;
    // Moves the end of the slur over the selected note to the next (> 0) or previous (< 0) note.
    void move_selected_slur_end(int direction);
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
    // Re-sorts the selected chord after a pitch change (the parser stores chords sorted, so the
    // source text must too) and keeps the note with `keep_selected` selected.
    void sort_selected_chord(const Pitch& keep_selected);
    int batch_depth_ = 0;
    Snapshot snapshot() const;
    void restore(Snapshot snap);
    void push_snapshot(Snapshot snap);
    std::optional<Snapshot> pending_snapshot_; // taken by begin_continuous_edit()
    bool typing_step_open_ = false;            // further keystrokes extend the last undo step
    double last_typing_sec_ = 0.0;
    bool batch_undo_pushed_ = false;
    bool batch_dirty_ = false;
};

} // namespace takt::ui
