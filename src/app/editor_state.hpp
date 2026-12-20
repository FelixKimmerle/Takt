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

    // Dragging a note vertically on the sheet
    bool dragging_note = false;
    bool drag_snapshot_taken = false;
    int drag_last_staff_pos = 0;

    // Toast notification
    std::string status_msg;
    double status_msg_until = 0.0;

    // Export modal settings
    std::string export_path = "score.pdf";
    int export_format_idx = 0; // 0=PDF, 1=SVG, 2=PNG, 3=JPG, 4=MP3, 5=TAKT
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
};

} // namespace takt::ui
