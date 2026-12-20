#include "panels.hpp"

#include "code_editor.hpp"
#include "export.hpp"
#include "takt_format.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace takt::ui
{
namespace
{

constexpr const char* kInstrumentNames[] = {"Piano", "Electric Piano", "Organ", "Plucked", "Harpsichord", "Sine"};

std::string replace_extension(const std::string& path, const char* new_ext)
{
    std::filesystem::path p(path);
    p.replace_extension(new_ext);
    return p.string();
}

} // namespace

LayoutOptions build_layout_options(const EditorState& ed)
{
    LayoutOptions opt;
    opt.paper = ed.paper_size;
    if (ed.dark_paper)
    {
        opt.paper_bg = {32, 34, 40, 255};
        opt.ink = {236, 239, 245, 255};
        opt.muted = {148, 154, 168, 255};
    }
    else
    {
        opt.paper_bg = {255, 255, 255, 255};
        opt.ink = {24, 24, 28, 255};
        opt.muted = {120, 124, 134, 255};
    }
    return opt;
}

void draw_header_bar(EditorState& ed, Synthesizer& synth, const UiPalette& pal, double now_sec, float header_height,
                     UiActionRequests& actions)
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();

    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(ImVec2(viewport->Size.x, header_height));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 8.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, pal.surface_bg);

    ImGui::Begin("##HeaderBar", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

    // File menu
    if (ImGui::Button("File"))
    {
        ImGui::OpenPopup("##FileMenu");
    }
    if (ImGui::BeginPopup("##FileMenu"))
    {
        if (ImGui::MenuItem("New Blank Score"))
        {
            ed.set_score(make_sample_blank(8));
            ed.current_file_path.clear();
            ed.set_status("Created blank score", now_sec);
        }
        if (ImGui::BeginMenu("Samples"))
        {
            if (ImGui::MenuItem("Nocturne in G (Grand Staff, Chords & Triplets)"))
            {
                ed.set_score(make_sample_piano_nocturne());
                ed.current_file_path.clear();
            }
            if (ImGui::MenuItem("Ode to Joy (Beethoven)"))
            {
                ed.set_score(make_sample_ode_to_joy());
                ed.current_file_path.clear();
            }
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Open .takt..."))
        {
            actions.open_file_dialog = true;
        }
        if (ImGui::MenuItem("Save .takt", "Ctrl+S"))
        {
            actions.save_file_quick = true;
        }
        if (ImGui::MenuItem("Save .takt As..."))
        {
            actions.save_file_as_dialog = true;
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Export PDF / SVG / PNG / JPG..."))
        {
            actions.open_export_modal = true;
        }
        ImGui::EndPopup();
    }

    ImGui::SameLine(0, 12);

    // Mode segmented switcher
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(3.0f, 0.0f));
    if (pill_button("Visual", ed.mode == EditorMode::Visual, pal))
    {
        ed.mode = EditorMode::Visual;
        ed.request_reset_dock = true;
    }
    ImGui::SameLine();
    if (pill_button("Simple (.takt)", ed.mode == EditorMode::SimpleSource, pal))
    {
        ed.mode = EditorMode::SimpleSource;
        ed.request_reset_dock = true;
    }
    ImGui::SameLine();
    if (pill_button("Studio", ed.mode == EditorMode::Studio, pal))
    {
        ed.mode = EditorMode::Studio;
        ed.request_reset_dock = true;
    }
    ImGui::PopStyleVar();

    ImGui::SameLine(0, 18);

    // Transport controls
    const bool is_playing = synth.is_playing();
    if (pill_button(is_playing ? "Pause" : "Play", is_playing, pal, ImVec2(66, 0)))
    {
        if (is_playing)
        {
            synth.pause();
        }
        else
        {
            synth.play();
        }
    }
    ImGui::SameLine(0, 4);
    if (ImGui::Button("Stop"))
    {
        synth.stop();
    }
    ImGui::SameLine(0, 10);

    ImGui::SetNextItemWidth(76.0f);
    if (ImGui::DragInt("##TempoHdr", &ed.score.tempo_bpm, 0.5f, 30, 300, "%d BPM"))
    {
        ed.commit_visual_edit();
    }
    ImGui::SameLine(0, 6);

    int inst_idx = static_cast<int>(ed.score.default_instrument);
    ImGui::SetNextItemWidth(114.0f);
    if (ImGui::Combo("##InstHdr", &inst_idx, kInstrumentNames, 6))
    {
        ed.push_undo();
        ed.score.default_instrument = static_cast<InstrumentPreset>(inst_idx);
        for (auto& staff : ed.score.staves)
        {
            staff.instrument = ed.score.default_instrument;
        }
        ed.commit_visual_edit();
    }
    ImGui::SameLine(0, 6);

    int vol_pct = static_cast<int>(std::lround(synth.master_volume() * 100.0f));
    ImGui::SetNextItemWidth(84.0f);
    if (ImGui::SliderInt("##VolHdr", &vol_pct, 0, 120, "Vol %d%%"))
    {
        synth.set_master_volume(static_cast<float>(vol_pct) / 100.0f);
    }

    // Right-aligned status toast, zoom, export, theme toggle
    const float right_group_w = 278.0f;
    if (ImGui::GetWindowWidth() - ImGui::GetCursorPosX() > right_group_w + 16.0f)
    {
        if (now_sec < ed.status_msg_until && !ed.status_msg.empty())
        {
            ImGui::SameLine(0, 14);
            ImGui::TextColored(pal.accent, "%s", ed.status_msg.c_str());
        }
        ImGui::SameLine(ImGui::GetWindowWidth() - right_group_w);
    }
    else
    {
        ImGui::SameLine(0, 12);
    }

    if (ImGui::Button("-##ZoomOut", ImVec2(26, 0)))
    {
        ed.zoom = std::clamp(ed.zoom - 0.15f, 0.5f, 3.0f);
    }
    ImGui::SameLine(0, 3);
    char zoom_lbl[16];
    std::snprintf(zoom_lbl, sizeof(zoom_lbl), "%.0f%%", ed.zoom * 100.0f);
    if (ImGui::Button(zoom_lbl, ImVec2(52, 0)))
    {
        ed.zoom = 1.25f;
    }
    ImGui::SameLine(0, 3);
    if (ImGui::Button("+##ZoomIn", ImVec2(26, 0)))
    {
        ed.zoom = std::clamp(ed.zoom + 0.15f, 0.5f, 3.0f);
    }
    ImGui::SameLine(0, 10);
    if (ImGui::Button("Export"))
    {
        actions.open_export_modal = true;
    }
    ImGui::SameLine(0, 6);
    if (ImGui::Button(ed.theme == ThemeMode::Light ? "Dark" : "Light", ImVec2(56, 0)))
    {
        ed.theme = (ed.theme == ThemeMode::Light) ? ThemeMode::Dark : ThemeMode::Light;
        apply_theme(ed.theme);
    }

    ImGui::GetWindowDrawList()->AddLine(
        ImVec2(viewport->Pos.x, viewport->Pos.y + header_height - 1.0f),
        ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + header_height - 1.0f),
        ImGui::ColorConvertFloat4ToU32(pal.border));

    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

void draw_palette_panel(EditorState& ed, const UiPalette& pal)
{
    ImGui::Begin("Palette");

    ImGui::SeparatorText("Tool");
    const float half_w = (ImGui::GetContentRegionAvail().x - 6.0f) * 0.5f;
    if (pill_button("Select", ed.tool == EditTool::Select, pal, ImVec2(half_w, 0)))
    {
        ed.tool = EditTool::Select;
    }
    ImGui::SameLine(0, 6);
    if (pill_button("Note", ed.tool == EditTool::InsertNote, pal, ImVec2(half_w, 0)))
    {
        ed.tool = EditTool::InsertNote;
    }
    if (pill_button("Chord", ed.tool == EditTool::InsertChord, pal, ImVec2(half_w, 0)))
    {
        ed.tool = EditTool::InsertChord;
    }
    ImGui::SameLine(0, 6);
    if (pill_button("Rest", ed.tool == EditTool::InsertRest, pal, ImVec2(half_w, 0)))
    {
        ed.tool = EditTool::InsertRest;
    }

    ImGui::SeparatorText("Duration");
    const auto* sel_ev = ed.selected_event();
    const Duration active_dur = sel_ev ? sel_ev->duration : ed.input_duration;

    struct DurBtn
    {
        const char* label;
        DurationBase base;
    };
    static constexpr DurBtn kDurBtns[] = {
        {"1/1", DurationBase::Whole},  {"1/2", DurationBase::Half},       {"1/4", DurationBase::Quarter},
        {"1/8", DurationBase::Eighth}, {"1/16", DurationBase::Sixteenth}, {"1/32", DurationBase::ThirtySecond},
    };
    const float third_w = (ImGui::GetContentRegionAvail().x - 10.0f) / 3.0f;
    for (int i = 0; i < 6; ++i)
    {
        if (i % 3 != 0)
        {
            ImGui::SameLine(0, 5);
        }
        if (pill_button(kDurBtns[i].label, active_dur.base == kDurBtns[i].base, pal, ImVec2(third_w, 0)))
        {
            ed.set_selected_duration(kDurBtns[i].base);
        }
    }
    if (pill_button(active_dur.dots == 2 ? "Dot .." : "Dot .", active_dur.dots > 0, pal, ImVec2(half_w, 0)))
    {
        ed.toggle_selected_dot();
    }
    ImGui::SameLine(0, 6);
    if (pill_button("Triplet 3", sel_ev && sel_ev->tuplet.active(), pal, ImVec2(half_w, 0)))
    {
        ed.toggle_selected_triplet();
    }

    ImGui::SeparatorText("Accidentals");
    const auto* sel_note = ed.selected_note();
    struct AccBtn
    {
        const char* label;
        int alter;
        bool force_nat;
    };
    static constexpr AccBtn kAccBtns[] = {
        {"Auto", 99, false},   {"Nat =", 0, true},  {"Sharp #", 1, false},
        {"Flat b", -1, false}, {"Dbl #", 2, false}, {"Dbl b", -2, false},
    };
    for (int i = 0; i < 6; ++i)
    {
        if (i % 2 != 0)
        {
            ImGui::SameLine(0, 6);
        }
        bool active = false;
        if (kAccBtns[i].alter == 99)
        {
            active = (ed.input_accidental == 99 && !sel_note);
        }
        else if (sel_note)
        {
            active = (sel_note->pitch.alter == kAccBtns[i].alter) &&
                     (!kAccBtns[i].force_nat || sel_note->pitch.force_accidental);
        }
        else
        {
            active = (ed.input_accidental == kAccBtns[i].alter);
        }
        if (pill_button(kAccBtns[i].label, active, pal, ImVec2(half_w, 0)))
        {
            ed.input_accidental = kAccBtns[i].alter;
            if (sel_note && kAccBtns[i].alter != 99)
            {
                ed.set_selected_accidental(kAccBtns[i].alter, kAccBtns[i].force_nat);
            }
        }
    }

    ImGui::SeparatorText("Expression");
    const uint8_t artic = sel_ev ? sel_ev->articulations : 0;
    if (pill_button("Tie ~", sel_note && sel_note->tie_start, pal, ImVec2(half_w, 0)))
    {
        ed.toggle_selected_tie();
    }
    ImGui::SameLine(0, 6);
    if (pill_button("Slur ( )", sel_ev && (sel_ev->slur_start || sel_ev->slur_end), pal, ImVec2(half_w, 0)))
    {
        ed.toggle_selected_slur();
    }
    if (pill_button("Staccato", (artic & ArticStaccato) != 0, pal, ImVec2(half_w, 0)))
    {
        ed.toggle_selected_articulation(ArticStaccato);
    }
    ImGui::SameLine(0, 6);
    if (pill_button("Accent", (artic & ArticAccent) != 0, pal, ImVec2(half_w, 0)))
    {
        ed.toggle_selected_articulation(ArticAccent);
    }
    if (pill_button("Tenuto", (artic & ArticTenuto) != 0, pal, ImVec2(half_w, 0)))
    {
        ed.toggle_selected_articulation(ArticTenuto);
    }
    ImGui::SameLine(0, 6);
    if (pill_button("Fermata", (artic & ArticFermata) != 0, pal, ImVec2(half_w, 0)))
    {
        ed.toggle_selected_articulation(ArticFermata);
    }

    ImGui::SeparatorText("Dynamics");
    static constexpr std::pair<const char*, Dynamic> kDynamics[] = {
        {"pp", Dynamic::PP}, {"p", Dynamic::P}, {"mp", Dynamic::MP},
        {"mf", Dynamic::MF}, {"f", Dynamic::F}, {"ff", Dynamic::FF},
    };
    for (int i = 0; i < 6; ++i)
    {
        if (i % 3 != 0)
        {
            ImGui::SameLine(0, 5);
        }
        if (pill_button(kDynamics[i].first, sel_ev && sel_ev->dynamic == kDynamics[i].second, pal, ImVec2(third_w, 0)))
        {
            ed.set_selected_dynamic(kDynamics[i].second);
        }
    }

    ImGui::SeparatorText("Measures");
    if (ImGui::Button("+ Add Measure", ImVec2(-1, 0)))
    {
        ed.add_measure(true);
    }
    if (ImGui::Button("Delete Measure", ImVec2(-1, 0)))
    {
        ed.delete_selected_measure();
    }

    ImGui::Spacing();
    ImGui::TextWrapped("Tip: Drag notes up/down to change pitch, or use A-G, 1-6, arrows & Space.");

    ImGui::End();
}

void draw_inspector_panel(EditorState& ed, const UiPalette& pal, UiActionRequests& actions)
{
    ImGui::Begin("Inspector");

    ImGui::SeparatorText("Score");
    if (ImGui::InputText("Title", &ed.score.title))
    {
        ed.commit_visual_edit();
    }
    if (ImGui::InputText("Subtitle", &ed.score.subtitle))
    {
        ed.commit_visual_edit();
    }
    if (ImGui::InputText("Composer", &ed.score.composer))
    {
        ed.commit_visual_edit();
    }

    // Time Signature fraction
    ImGui::AlignTextToFramePadding();
    ImGui::Text("Time");
    ImGui::SameLine(72);
    ImGui::SetNextItemWidth(54);
    if (ImGui::InputInt("##TSNum", &ed.score.time_sig.num, 0, 0))
    {
        ed.score.time_sig.num = std::clamp(ed.score.time_sig.num, 1, 24);
        ed.commit_visual_edit();
    }
    ImGui::SameLine(0, 4);
    ImGui::Text("/");
    ImGui::SameLine(0, 4);

    static constexpr int kDens[] = {1, 2, 4, 8, 16};
    static const char* const kDenLbls[] = {"1", "2", "4", "8", "16"};
    int den_idx = 2;
    for (int i = 0; i < 5; ++i)
    {
        if (kDens[i] == ed.score.time_sig.den)
        {
            den_idx = i;
        }
    }
    ImGui::SetNextItemWidth(58);
    if (ImGui::Combo("##TSDen", &den_idx, kDenLbls, 5))
    {
        ed.score.time_sig.den = kDens[den_idx];
        ed.commit_visual_edit();
    }

    static const char* const kMajorKeys[] = {"Cb (7b)", "Gb (6b)", "Db (5b)", "Ab (4b)", "Eb (3b)",
                                             "Bb (2b)", "F (1b)",  "C (0)",   "G (1#)",  "D (2#)",
                                             "A (3#)",  "E (4#)",  "B (5#)",  "F# (6#)", "C# (7#)"};
    int key_idx = std::clamp(ed.score.key_sig.fifths + 7, 0, 14);
    if (ImGui::Combo("Key", &key_idx, kMajorKeys, 15))
    {
        ed.push_undo();
        ed.score.key_sig.fifths = key_idx - 7;
        ed.commit_visual_edit();
    }

    int paper_idx = static_cast<int>(ed.paper_size);
    static const char* const kPapers[] = {"A4", "US Letter"};
    if (ImGui::Combo("Paper", &paper_idx, kPapers, 2))
    {
        ed.paper_size = static_cast<PaperSize>(paper_idx);
        ed.layout_dirty = true;
    }
    if (ImGui::Checkbox("Dark Paper Sheet", &ed.dark_paper))
    {
        ed.layout_dirty = true;
    }

    ImGui::SeparatorText("Display");
    if (ImGui::Checkbox("VSync (Display Refresh)", &ed.vsync))
    {
        actions.vsync_changed = true;
    }
    ImGui::Checkbox("Power-Save When Idle", &ed.power_save_idle);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Pause rendering when idle (no mouse/key activity or playback)");
    }
    ImGui::Checkbox("Live Reload File (Helix)", &ed.watch_file);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Automatically reload when the open .takt file is saved externally");
    }

    ImGui::SeparatorText("Staves");
    static const char* const kClefNames[] = {"Treble", "Bass", "Alto", "Tenor"};
    for (size_t staff_idx = 0; staff_idx < ed.score.staves.size(); ++staff_idx)
    {
        ImGui::PushID(static_cast<int>(staff_idx));
        auto& staff = ed.score.staves[staff_idx];
        char hdr[64];
        std::snprintf(hdr, sizeof(hdr), "Staff %zu: %s", staff_idx + 1,
                      staff.name.empty() ? clef_to_string(staff.clef) : staff.name.c_str());
        if (ImGui::TreeNodeEx(hdr, ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (ImGui::InputText("Name", &staff.name))
            {
                ed.commit_visual_edit();
            }
            int clef_idx = static_cast<int>(staff.clef);
            if (ImGui::Combo("Clef", &clef_idx, kClefNames, 4))
            {
                ed.push_undo();
                staff.clef = static_cast<Clef>(clef_idx);
                if (staff_idx == 0)
                {
                    ed.score.default_clef = staff.clef;
                }
                ed.commit_visual_edit();
            }
            int voice_idx = static_cast<int>(staff.instrument);
            if (ImGui::Combo("Voice", &voice_idx, kInstrumentNames, 6))
            {
                ed.push_undo();
                staff.instrument = static_cast<InstrumentPreset>(voice_idx);
                ed.commit_visual_edit();
            }
            if (ed.score.staves.size() > 1 && ImGui::SmallButton("Remove Staff"))
            {
                ed.remove_staff(staff_idx);
                ImGui::TreePop();
                ImGui::PopID();
                break;
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }

    const float half_w = (ImGui::GetContentRegionAvail().x - 6.0f) * 0.5f;
    if (ImGui::Button("+ Treble", ImVec2(half_w, 0)))
    {
        ed.add_staff(Clef::Treble);
    }
    ImGui::SameLine(0, 6);
    if (ImGui::Button("+ Bass", ImVec2(half_w, 0)))
    {
        ed.add_staff(Clef::Bass);
    }

    ImGui::SeparatorText("Selection");
    if (Event* ev = ed.selected_event())
    {
        ImGui::TextColored(pal.text_muted, "Staff %zu · Measure %zu · Event %zu", ed.sel.staff_idx + 1,
                           ed.sel.measure_idx + 1, ed.sel.event_idx + 1);
        if (ev->is_rest)
        {
            ImGui::Text("Rest (%s)", ev->is_whole_measure_rest ? "whole measure" : "timed");
            if (ImGui::Button("Convert to Note (C4)", ImVec2(-1, 0)))
            {
                ed.push_undo();
                ev->is_rest = false;
                ev->is_whole_measure_rest = false;
                const auto clef = ed.score.effective_clef(ed.sel.staff_idx, ed.sel.measure_idx);
                const auto key_sig = ed.score.effective_key(ed.sel.staff_idx, ed.sel.measure_idx);
                Note note;
                note.pitch = Score::staff_pos_to_pitch(4, clef, key_sig);
                ev->notes.push_back(note);
                ed.commit_visual_edit();
            }
        }
        else
        {
            ImGui::Text("Notes in %s:", ev->notes.size() > 1 ? "Chord" : "Event");
            for (size_t note_idx = 0; note_idx < ev->notes.size(); ++note_idx)
            {
                ImGui::PushID(static_cast<int>(note_idx));
                if (pill_button(ev->notes[note_idx].pitch.to_string().c_str(), note_idx == ed.sel.note_idx, pal,
                                ImVec2(72, 0)))
                {
                    ed.sel.note_idx = note_idx;
                    ed.preview_pitch(ev->notes[note_idx].pitch, ed.sel.staff_idx);
                }
                if (ev->notes.size() > 1)
                {
                    ImGui::SameLine();
                    if (ImGui::SmallButton("x"))
                    {
                        ed.sel.note_idx = note_idx;
                        ed.remove_selected_note_from_chord();
                        ImGui::PopID();
                        break;
                    }
                }
                ImGui::PopID();
            }
            if (ImGui::Button("+ Stack Third Above", ImVec2(-1, 0)))
            {
                if (const auto* sel_note = ed.selected_note())
                {
                    const auto key_sig = ed.score.effective_key(ed.sel.staff_idx, ed.sel.measure_idx);
                    Pitch next_pitch = Pitch::from_diatonic(sel_note->pitch.diatonic_index() + 2);
                    next_pitch.alter = key_sig.default_alter(next_pitch.step);
                    ed.add_pitch_to_selected_chord(next_pitch);
                }
            }
            if (ImGui::Button("Convert to Rest", ImVec2(-1, 0)))
            {
                ed.push_undo();
                ev->is_rest = true;
                ev->notes.clear();
                ed.commit_visual_edit();
            }
        }

        auto& measure = ed.score.staves[ed.sel.staff_idx].measures[ed.sel.measure_idx];
        static const char* const kBarlines[] = {"Normal |",        "Double ||",     "Final |]",
                                                "Repeat Start |:", "Repeat End :|", "Repeat Both :|:"};
        int barline_idx = static_cast<int>(measure.end_barline);
        if (ImGui::Combo("End Barline", &barline_idx, kBarlines, 6))
        {
            ed.push_undo();
            for (auto& staff : ed.score.staves)
            {
                if (ed.sel.measure_idx < staff.measures.size())
                {
                    staff.measures[ed.sel.measure_idx].end_barline = static_cast<Barline>(barline_idx);
                }
            }
            ed.commit_visual_edit();
        }

        if (ImGui::Button("Delete Event", ImVec2(-1, 0)))
        {
            ed.delete_selected();
        }
    }
    else
    {
        ImGui::TextColored(pal.text_muted, "Click any note or rest on the sheet to inspect and edit.");
    }

    ImGui::End();
}

void draw_source_panel(EditorState& ed, const UiFonts& ui_fonts, const UiPalette& pal)
{
    ImGui::Begin("Source (.takt)");

    if (ed.source_errors.empty())
    {
        ImGui::TextColored(pal.success, "Valid .takt · %d measure%s · %zu %s", ed.score.measure_count(),
                           ed.score.measure_count() == 1 ? "" : "s", ed.score.staves.size(),
                           ed.score.staves.size() == 1 ? "staff" : "staves");
    }
    else
    {
        const auto& err = ed.source_errors.front();
        ImGui::TextColored(pal.danger, "Line %d:%d: %s", err.line, err.col, err.message.c_str());
    }

    if (ImGui::CollapsingHeader("Syntax Reference"))
    {
        ImGui::PushFont(ui_fonts.mono);
        ImGui::TextWrapped("Notes:    C4/4 D#4/8 Bb3/2. F=4/4   (sticky octave & duration)\n"
                           "Chords:   [C4 E4 G4]/2              Rests: r/4, R (whole bar)\n"
                           "Triplets: 3{C4/8 D4/8 E4/8}         Ties: C4/2~ C4/4\n"
                           "Slurs:    (C4/4 D4/4 E4/4)          Artic: ! stacc ^ acc _ ten @ ferm\n"
                           "Dynamics: \\pp \\p \\mp \\mf \\f \\ff    Changes: @time(3/4) @key(G) @clef(bass)");
        ImGui::PopFont();
    }

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    if (render_takt_code_editor("##TaktSource", ed.takt_source, ed.source_analysis, ui_fonts.mono, ed.theme, pal,
                                ImVec2(avail.x, std::max(120.0f, avail.y - 4.0f))))
    {
        ed.apply_source_edit();
    }

    ImGui::End();
}

void draw_export_modal(EditorState& ed, const FontBundle& music_fonts, const UiPalette& pal, double now_sec,
                       UiActionRequests& actions)
{
    if (actions.open_export_modal)
    {
        ImGui::OpenPopup("Export Sheet");
        actions.open_export_modal = false;
    }

    ImGui::SetNextWindowSize(ImVec2(460, 0), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Export Sheet", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        return;
    }

    static const char* const kFmtLabels[] = {"PDF", "SVG", "PNG", "JPG", ".takt"};
    static const char* const kFmtExts[] = {".pdf", ".svg", ".png", ".jpg", ".takt"};

    ImGui::Text("Format");
    for (int i = 0; i < 5; ++i)
    {
        if (i > 0)
        {
            ImGui::SameLine(0, 5);
        }
        if (pill_button(kFmtLabels[i], ed.export_format_idx == i, pal, ImVec2(78, 0)))
        {
            ed.export_format_idx = i;
            ed.export_path = replace_extension(ed.export_path, kFmtExts[i]);
        }
    }

    ImGui::Spacing();
    ImGui::SetNextItemWidth(320.0f);
    ImGui::InputText("File", &ed.export_path);
    ImGui::SameLine();
    if (ImGui::Button("Browse..."))
    {
        actions.export_browse_dialog = true;
    }

    if (ed.export_format_idx == 2 || ed.export_format_idx == 3)
    {
        ImGui::SliderFloat("DPI", &ed.export_dpi, 96.0f, 360.0f, "%.0f DPI");
    }
    if (ed.export_format_idx == 3)
    {
        ImGui::SliderInt("JPG Quality", &ed.export_jpg_quality, 50, 100);
    }
    if (ed.export_format_idx == 1 || ed.export_format_idx == 2)
    {
        ImGui::Checkbox("Transparent Background", &ed.export_transparent);
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (pill_button("Export", true, pal, ImVec2(120, 0)))
    {
        std::string err;
        bool ok = false;
        const SheetLayout exp_layout = layout_score(ed.score, music_fonts, build_layout_options(ed));
        switch (ed.export_format_idx)
        {
        case 0:
            ok = export_pdf(ed.export_path, exp_layout, music_fonts, &err);
            break;
        case 1:
            ok = export_svg(ed.export_path, exp_layout, music_fonts, -1, ed.export_transparent, &err);
            break;
        case 2:
            ok = export_png(ed.export_path, exp_layout, music_fonts, ed.export_dpi, ed.export_transparent, -1, &err);
            break;
        case 3:
            ok = export_jpg(ed.export_path, exp_layout, music_fonts, ed.export_dpi, ed.export_jpg_quality, -1, &err);
            break;
        case 4:
            ok = save_takt_file(ed.export_path, ed.score, &err);
            break;
        default:
            break;
        }
        if (ok)
        {
            ed.set_status("Exported " + ed.export_path, now_sec, 4.5);
            ImGui::CloseCurrentPopup();
        }
        else
        {
            ed.set_status("Export error: " + err, now_sec, 5.0);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(96, 0)))
    {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace takt::ui
