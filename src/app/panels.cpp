#include "panels.hpp"

#include "code_editor.hpp"
#include "export.hpp"
#include "file_dialogs.hpp"
#include "takt_format.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <utility>

namespace takt::ui
{
namespace
{

constexpr const char* kInstrumentNames[] = {"Piano", "Electric Piano", "Organ", "Plucked", "Harpsichord", "Sine"};

std::string replace_extension(const std::string& path, const char* new_ext)
{
    std::filesystem::path p = utf8_to_path(path);
    p.replace_extension(new_ext);
    return path_to_utf8(p);
}

// Draws `text` on one line, cut with "..." so it is at most `max_w` wide (nothing if no room).
void text_fitted(const std::string& text, float max_w, const ImVec4& color)
{
    if (ImGui::CalcTextSize(text.c_str()).x <= max_w)
    {
        ImGui::TextColored(color, "%s", text.c_str());
        return;
    }
    const float dots_w = ImGui::CalcTextSize("...").x;
    size_t n = text.size();
    while (n > 0 && ImGui::CalcTextSize(text.data(), text.data() + n).x + dots_w > max_w)
    {
        --n;
        while (n > 0 && (static_cast<unsigned char>(text[n]) & 0xC0) == 0x80) // keep UTF-8 sequences whole
        {
            --n;
        }
    }
    if (n > 0)
    {
        ImGui::TextColored(color, "%s...", text.substr(0, n).c_str());
    }
    else
    {
        ImGui::Dummy(ImVec2(0.0f, ImGui::GetTextLineHeight()));
    }
}

// Applied at the start of the next frame (App::frame): calling apply_theme() inside a window's
// PushStyleColor scope would let the matching Pop restore stale colors.
void toggle_theme(EditorState& ed)
{
    ed.theme = (ed.theme == ThemeMode::Light) ? ThemeMode::Dark : ThemeMode::Light;
    ed.dark_paper = (ed.theme == ThemeMode::Dark); // paper follows the theme; it can be changed after
    ed.layout_dirty = true;
}

// "Label     [-] value [+]" inside a menu. Clicking the value calls `on_step(0)` (reset).
template <typename OnStep>
void menu_stepper(const char* label, const char* value_id, const UiPalette& pal, ThemeMode mode, OnStep on_step)
{
    ImGui::PushID(label);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(150.0f);
    if (pill_button("-", false, pal, ImVec2(28, 0), mode))
    {
        on_step(-1);
    }
    ImGui::SameLine(0, 4);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
    if (ImGui::Button(value_id, ImVec2(64, 0)))
    {
        on_step(0);
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
    {
        ImGui::SetTooltip("Reset");
    }
    ImGui::SameLine(0, 4);
    if (pill_button("+", false, pal, ImVec2(28, 0), mode))
    {
        on_step(1);
    }
    ImGui::PopID();
}

void draw_view_menu(EditorState& ed, const UiPalette& pal)
{
    bool dark = ed.theme == ThemeMode::Dark;
    if (ImGui::MenuItem("Dark Theme", nullptr, &dark))
    {
        toggle_theme(ed);
    }
    if (ImGui::MenuItem("Dark Paper", nullptr, &ed.dark_paper))
    {
        ed.layout_dirty = true;
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Fit Sheet to Width", "Ctrl+9"))
    {
        ed.request_fit_width = true;
    }
    if (ImGui::MenuItem("Reset Sheet Zoom", "Ctrl+0"))
    {
        ed.zoom = EditorState::kDefaultZoom;
    }
    ImGui::Separator();
    char value[32];
    std::snprintf(value, sizeof(value), "%.0f %%###UiSize", ed.ui_size * 100.0f);
    menu_stepper("Interface Size", value, pal, ed.theme,
                 [&](int step)
                 {
                     ed.change_ui_size(step);
                 });
    std::snprintf(value, sizeof(value), "%.0f px###SourceFontSizeMenu", ed.source_font_px);
    menu_stepper("Source Font Size", value, pal, ed.theme,
                 [&](int step)
                 {
                     ed.change_source_font_size(step);
                 });
    ImGui::Spacing();
    ImGui::TextDisabled("Settings are saved automatically.");
}

// Source panel font size: Ctrl+Wheel over the panel, Ctrl+Plus / Ctrl+Minus / Ctrl+0 while it has
// focus. Call inside the panel window.
void handle_source_font_keys(EditorState& ed)
{
    const ImGuiIO& io = ImGui::GetIO();
    if (!io.KeyCtrl)
    {
        return;
    }
    // Dear ImGui does not scroll windows while Ctrl is held, so the wheel is free for zooming.
    if (io.MouseWheel != 0.0f && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
    {
        ed.change_source_font_size(io.MouseWheel > 0.0f ? 1 : -1);
    }
    if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows))
    {
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Equal) || ImGui::IsKeyPressed(ImGuiKey_KeypadAdd))
    {
        ed.change_source_font_size(1);
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_Minus) || ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract))
    {
        ed.change_source_font_size(-1);
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_0, false) || ImGui::IsKeyPressed(ImGuiKey_Keypad0, false))
    {
        ed.change_source_font_size(0);
    }
}

// For text fields, drags and number inputs bound to the score (call right after the widget): the
// whole interaction is one undo step, recorded on the first real change.
void track_continuous_edit(EditorState& ed, bool changed)
{
    if (ImGui::IsItemActivated())
    {
        ed.begin_continuous_edit();
    }
    if (changed)
    {
        ed.commit_continuous_edit();
    }
}

} // namespace

LayoutOptions build_layout_options(const EditorState& ed)
{
    LayoutOptions opt;
    opt.paper = ed.paper_size;
    if (ed.dark_paper)
    {
        opt.use_dark_paper();
    }
    return opt;
}

void toggle_tie(EditorState& ed)
{
    if (!ed.toggle_selected_tie())
    {
        ed.set_status("A tie needs the same pitch next; use Slur for other notes", ImGui::GetTime());
    }
}

void draw_header_bar(EditorState& ed, Synthesizer& synth, const UiFonts& ui_fonts, const UiPalette& pal, double now_sec,
                     float header_height, UiActionRequests& actions)
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();

    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(ImVec2(viewport->Size.x, header_height));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 10.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));

    ImGui::Begin("##HeaderBar", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

    // Subtle frosted glass headerbar backdrop + hairline divider
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 h0 = viewport->Pos;
    const ImVec2 h1(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + header_height);
    dl->AddRectFilledMultiColor(
        h0, h1, ImGui::ColorConvertFloat4ToU32(pal.glass_top), ImGui::ColorConvertFloat4ToU32(pal.glass_top),
        ImGui::ColorConvertFloat4ToU32(pal.glass_bot), ImGui::ColorConvertFloat4ToU32(pal.glass_bot));
    dl->AddLine(ImVec2(h0.x, h0.y + 0.5f), ImVec2(h1.x, h0.y + 0.5f),
                ImGui::ColorConvertFloat4ToU32(pal.glass_specular), 1.0f);
    dl->AddLine(ImVec2(h0.x, h1.y - 1.0f), ImVec2(h1.x, h1.y - 1.0f), ImGui::ColorConvertFloat4ToU32(pal.border), 1.0f);

    // Left: File button + document title
    const float ctrl_y = (header_height - 28.0f) * 0.5f;
    ImGui::SetCursorPosY(ctrl_y);
    if (pill_button("File", false, pal, ImVec2(52, 28), ed.theme))
    {
        ImGui::OpenPopup("##FileMenu");
    }
    if (ImGui::BeginPopup("##FileMenu"))
    {
        if (ImGui::MenuItem("New Blank Score"))
        {
            ed.new_document(make_sample_blank(8));
            ed.set_status("Created blank score", now_sec);
        }
        if (ImGui::BeginMenu("Samples"))
        {
            static constexpr std::pair<const char*, Score (*)()> kSamples[] = {
                {"Nocturne in G (Grand Staff, Chords & Triplets)", make_sample_piano_nocturne},
                {"Ode to Joy (Beethoven)", make_sample_ode_to_joy},
                {"Alle meine Entchen (Grand Staff)", make_sample_alle_meine_entchen},
                {"Jingle Bells (Multi-Page Arrangement)", make_sample_jingle_bells},
            };
            for (const auto& [label, make] : kSamples)
            {
                if (ImGui::MenuItem(label))
                {
                    ed.new_document(make());
                }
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
        if (ImGui::MenuItem("Export PDF / SVG / PNG / JPG / MP3..."))
        {
            actions.open_export_modal = true;
        }
        ImGui::EndPopup();
    }
    ImGui::SameLine(0, 6);
    ImGui::SetCursorPosY(ctrl_y);
    if (pill_button("View", false, pal, ImVec2(56, 28), ed.theme))
    {
        ImGui::OpenPopup("##ViewMenu");
    }
    if (ImGui::BeginPopup("##ViewMenu"))
    {
        draw_view_menu(ed, pal);
        ImGui::EndPopup();
    }

    // Layout from both ends: the right cluster is anchored at the right edge, the mode switch is
    // centered unless that would hit the cluster, and the title gets the space in between.
    // Below ~950 units (only possible in tiny windows) the volume slider is left out.
    constexpr float kRightFull = 420.0f; // tempo, instrument, volume, Export, theme
    constexpr float kVolumeW = 84.0f + 10.0f;
    static const char* const kModeLabels[] = {"Visual", "Simple", "Studio"};
    const float seg_w = segmented_control_width(kModeLabels, 3);
    ImGui::SameLine(0, 12);
    const float title_x = ImGui::GetCursorPosX();
    const float min_title_w = 120.0f;
    const bool show_volume = title_x + min_title_w + 18.0f + seg_w + 16.0f + kRightFull + 14.0f <= viewport->Size.x;
    const float right_x = viewport->Size.x - 14.0f - (show_volume ? kRightFull : kRightFull - kVolumeW);
    const float seg_x =
        std::max(title_x + min_title_w + 18.0f, std::min((viewport->Size.x - seg_w) * 0.5f, right_x - 16.0f - seg_w));

    // Left: document title and the latest status message, cut with "..." to fit before the switch.
    // Match the buttons' row Y and frame baseline so text aligns with File and View instead of
    // double-adding the SameLine() baseline offset.
    ImGui::SetCursorPosY(ctrl_y);
    ImGui::AlignTextToFramePadding();
    const float title_space = seg_x - 18.0f - title_x;
    const bool show_status = now_sec < ed.status_msg_until && !ed.status_msg.empty();
    if (ui_fonts.sans_bold)
    {
        ImGui::PushFont(ui_fonts.sans_bold);
    }
    const std::string title = ed.score.title.empty() ? "Untitled" : ed.score.title;
    const float title_w =
        std::min(ImGui::CalcTextSize(title.c_str()).x, show_status ? title_space * 0.4f : title_space);
    text_fitted(title, title_w, pal.text_primary);
    if (ui_fonts.sans_bold)
    {
        ImGui::PopFont();
    }
    if (show_status)
    {
        ImGui::SameLine(0, 12);
        ImGui::SetCursorPosY(ctrl_y);
        ImGui::AlignTextToFramePadding();
        text_fitted(ed.status_msg, seg_x - 18.0f - ImGui::GetCursorPosX(), pal.accent);
    }

    // Center: macOS / AdwViewSwitcher segmented mode control
    ImGui::SetCursorPos(ImVec2(seg_x, (header_height - 30.0f) * 0.5f));
    int mode_idx = static_cast<int>(ed.mode);
    if (segmented_control("ModeSwitch", kModeLabels, 3, &mode_idx, pal, ed.theme, 30.0f))
    {
        ed.mode = static_cast<EditorMode>(mode_idx);
        ed.request_reset_dock = true;
    }

    // Right cluster: Tempo, Instrument, sleek Volume slider, Export pill, Theme toggle
    ImGui::SetCursorPos(ImVec2(std::max(seg_x + seg_w + 16.0f, right_x), ctrl_y));

    ImGui::SetNextItemWidth(76.0f);
    track_continuous_edit(ed, ImGui::DragInt("##TempoHdr", &ed.score.tempo_bpm, 0.5f, 30, 300, "%d BPM"));
    ImGui::SameLine(0, 6);

    int inst_idx = static_cast<int>(ed.score.default_instrument);
    ImGui::SetNextItemWidth(108.0f);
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
    ImGui::SameLine(0, 8);

    if (show_volume)
    {
        ImGui::SetCursorPosY((header_height - 22.0f) * 0.5f);
        int vol_pct = static_cast<int>(std::lround(synth.master_volume() * 100.0f));
        if (thin_slider_int("##VolHdr", &vol_pct, 0, 120, pal, ed.theme, 84.0f))
        {
            synth.set_master_volume(static_cast<float>(vol_pct) / 100.0f);
        }
        ImGui::SameLine(0, 10);
    }
    ImGui::SetCursorPosY(ctrl_y);
    if (pill_button("Export", true, pal, ImVec2(66, 28), ed.theme))
    {
        actions.open_export_modal = true;
    }
    ImGui::SameLine(0, 6);
    if (pill_button(ed.theme == ThemeMode::Light ? "Dark" : "Light", false, pal, ImVec2(56, 28), ed.theme))
    {
        toggle_theme(ed);
    }

    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

void draw_palette_panel(EditorState& ed, const UiFonts& ui_fonts, const UiPalette& pal)
{
    ImGui::Begin("Palette");

    // ---- TOOL ----
    section_heading("TOOL", pal, ui_fonts.sans_small);
    begin_card("ToolCard", pal, ed.theme);
    {
        const float inner_w = ImGui::GetContentRegionAvail().x - 20.0f;
        const float half_w = (inner_w - 6.0f) * 0.5f;
        if (pill_button("Select", ed.tool == EditTool::Select, pal, ImVec2(half_w, 28), ed.theme))
        {
            ed.tool = EditTool::Select;
        }
        ImGui::SameLine(0, 6);
        if (pill_button("Note", ed.tool == EditTool::InsertNote, pal, ImVec2(half_w, 28), ed.theme))
        {
            ed.tool = EditTool::InsertNote;
        }
        if (pill_button("Chord", ed.tool == EditTool::InsertChord, pal, ImVec2(half_w, 28), ed.theme))
        {
            ed.tool = EditTool::InsertChord;
        }
        ImGui::SameLine(0, 6);
        if (pill_button("Rest", ed.tool == EditTool::InsertRest, pal, ImVec2(half_w, 28), ed.theme))
        {
            ed.tool = EditTool::InsertRest;
        }
    }
    end_card(pal, ed.theme);

    // ---- DURATION ----
    section_heading("DURATION", pal, ui_fonts.sans_small);
    begin_card("DurCard", pal, ed.theme);
    {
        const float inner_w = ImGui::GetContentRegionAvail().x - 20.0f;
        const float third_w = (inner_w - 10.0f) / 3.0f;
        const float half_w = (inner_w - 6.0f) * 0.5f;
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
        for (int i = 0; i < 6; ++i)
        {
            if (i % 3 != 0)
            {
                ImGui::SameLine(0, 5);
            }
            if (pill_button(kDurBtns[i].label, active_dur.base == kDurBtns[i].base, pal, ImVec2(third_w, 27), ed.theme))
            {
                ed.set_selected_duration(kDurBtns[i].base);
            }
        }
        card_divider(pal);
        if (pill_button(active_dur.dots == 2 ? "Dot .." : "Dot .", active_dur.dots > 0, pal, ImVec2(half_w, 27),
                        ed.theme))
        {
            ed.toggle_selected_dot();
        }
        ImGui::SameLine(0, 6);
        if (pill_button("Triplet 3", sel_ev && sel_ev->tuplet.active(), pal, ImVec2(half_w, 27), ed.theme))
        {
            ed.toggle_selected_triplet();
        }
    }
    end_card(pal, ed.theme);

    // ---- ACCIDENTALS ----
    section_heading("ACCIDENTALS", pal, ui_fonts.sans_small);
    begin_card("AccCard", pal, ed.theme);
    {
        const float inner_w = ImGui::GetContentRegionAvail().x - 20.0f;
        const float half_w = (inner_w - 6.0f) * 0.5f;
        const auto* sel_note = ed.selected_note();
        const bool sel_has_acc = ed.selected_note_has_accidental();
        struct AccBtn
        {
            const char* label;
            int alter; // EditorState::kNoAccidental: follow the key signature
            const char* tip;
        };
        static constexpr AccBtn kAccBtns[] = {
            {"None", EditorState::kNoAccidental, "No accidental: the note follows the key signature"},
            {"Nat =", 0, "Natural"},
            {"Sharp #", 1, "Sharp"},
            {"Flat b", -1, "Flat"},
            {"Dbl #", 2, "Double sharp"},
            {"Dbl b", -2, "Double flat"},
        };
        const AccBtn* clicked = nullptr;
        bool remove = false;
        for (int i = 0; i < 6; ++i)
        {
            if (i % 2 != 0)
            {
                ImGui::SameLine(0, 6);
            }
            const AccBtn& btn = kAccBtns[i];
            const bool none = btn.alter == EditorState::kNoAccidental;
            bool active = ed.input_accidental == btn.alter;
            if (sel_note)
            {
                active = none ? !sel_has_acc : (sel_has_acc && sel_note->pitch.alter == btn.alter);
            }
            if (pill_button(btn.label, active, pal, ImVec2(half_w, 26), ed.theme))
            {
                clicked = &btn;
                remove = none || active; // clicking the active accidental again removes it
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", btn.tip);
            }
        }
        if (clicked) // applied after the loop: an edit rebuilds the score and invalidates sel_note
        {
            // With the Select tool a click only changes the selected note, not the notes added later.
            if (!sel_note || ed.tool != EditTool::Select)
            {
                ed.input_accidental = remove ? EditorState::kNoAccidental : clicked->alter;
            }
            if (sel_note && remove)
            {
                ed.clear_selected_accidental();
            }
            else if (sel_note)
            {
                ed.set_selected_accidental(clicked->alter, clicked->alter == 0);
            }
        }
    }
    end_card(pal, ed.theme);

    // ---- EXPRESSION & DYNAMICS ----
    section_heading("EXPRESSION", pal, ui_fonts.sans_small);
    begin_card("ExprCard", pal, ed.theme);
    {
        const float inner_w = ImGui::GetContentRegionAvail().x - 20.0f;
        const float half_w = (inner_w - 6.0f) * 0.5f;
        const float third_w = (inner_w - 10.0f) / 3.0f;
        const auto* sel_ev = ed.selected_event();
        const auto* sel_note = ed.selected_note();
        // Copies: any edit below rebuilds the score and invalidates the pointers.
        const uint8_t artic = sel_ev ? sel_ev->articulations : 0;
        const std::optional<Dynamic> dynamic = sel_ev ? std::optional(sel_ev->dynamic) : std::nullopt;

        if (pill_button("Tie ~", sel_note && sel_note->tie_start, pal, ImVec2(half_w, 26), ed.theme))
        {
            toggle_tie(ed);
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("Joins this note with the next one of the same pitch into one longer sound (T)");
        }
        ImGui::SameLine(0, 6);
        if (pill_button("Slur ( )", ed.selected_event_in_slur(), pal, ImVec2(half_w, 26), ed.theme))
        {
            ed.toggle_selected_slur();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("Phrase mark: play the notes smoothly connected (S)\n"
                              "Select several notes to slur from the first to the last,\n"
                              "or move the end with Shift+Left / Shift+Right");
        }
        if (pill_button("Staccato", (artic & ArticStaccato) != 0, pal, ImVec2(half_w, 26), ed.theme))
        {
            ed.toggle_selected_articulation(ArticStaccato);
        }
        ImGui::SameLine(0, 6);
        if (pill_button("Accent", (artic & ArticAccent) != 0, pal, ImVec2(half_w, 26), ed.theme))
        {
            ed.toggle_selected_articulation(ArticAccent);
        }
        if (pill_button("Tenuto", (artic & ArticTenuto) != 0, pal, ImVec2(half_w, 26), ed.theme))
        {
            ed.toggle_selected_articulation(ArticTenuto);
        }
        ImGui::SameLine(0, 6);
        if (pill_button("Fermata", (artic & ArticFermata) != 0, pal, ImVec2(half_w, 26), ed.theme))
        {
            ed.toggle_selected_articulation(ArticFermata);
        }

        card_divider(pal);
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
            if (pill_button(kDynamics[i].first, dynamic == kDynamics[i].second, pal, ImVec2(third_w, 25), ed.theme))
            {
                ed.set_selected_dynamic(kDynamics[i].second);
            }
        }
    }
    end_card(pal, ed.theme);

    // ---- MEASURES ----
    section_heading("MEASURES", pal, ui_fonts.sans_small);
    begin_card("MeasCard", pal, ed.theme);
    {
        const float inner_w = ImGui::GetContentRegionAvail().x - 20.0f;
        const float half_w = (inner_w - 6.0f) * 0.5f;
        if (pill_button("+ Add", false, pal, ImVec2(half_w, 27), ed.theme))
        {
            ed.add_measure(true);
        }
        ImGui::SameLine(0, 6);
        if (pill_button("Delete", false, pal, ImVec2(half_w, 27), ed.theme))
        {
            ed.delete_selected_measure();
        }
    }
    end_card(pal, ed.theme);

    ImGui::End();
}

namespace
{

void draw_selection_card(EditorState& ed, const UiFonts& ui_fonts, const UiPalette& pal)
{
    section_heading("SELECTION", pal, ui_fonts.sans_small);
    begin_card("SelCard", pal, ed.theme);
    if (Event* ev = ed.selected_event())
    {
        ImGui::TextColored(pal.text_muted, "Staff %zu  ·  Bar %zu  ·  Event %zu", ed.sel.staff_idx + 1,
                           ed.sel.measure_idx + 1, ed.sel.event_idx + 1);
        card_divider(pal);

        const float inner_w = ImGui::GetContentRegionAvail().x - 20.0f;
        if (ev->is_rest)
        {
            ImGui::Text("Rest (%s)", ev->is_whole_measure_rest ? "whole measure" : "timed");
            if (pill_button("Convert to Note", false, pal, ImVec2(inner_w, 26), ed.theme))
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
            for (size_t note_idx = 0; note_idx < ev->notes.size(); ++note_idx)
            {
                if (note_idx > 0 && note_idx % 3 != 0)
                {
                    ImGui::SameLine(0, 5);
                }
                ImGui::PushID(static_cast<int>(note_idx));
                if (pill_button(ev->notes[note_idx].pitch.to_string().c_str(), note_idx == ed.sel.note_idx, pal,
                                ImVec2(58, 25), ed.theme))
                {
                    ed.sel.note_idx = note_idx;
                    ed.preview_pitch(ev->notes[note_idx].pitch, ed.sel.staff_idx);
                }
                ImGui::PopID();
            }

            const float half_w = (inner_w - 6.0f) * 0.5f;
            if (pill_button("+ Stack 3rd", false, pal, ImVec2(half_w, 26), ed.theme))
            {
                if (const auto* sel_note = ed.selected_note())
                {
                    const auto key_sig = ed.score.effective_key(ed.sel.staff_idx, ed.sel.measure_idx);
                    Pitch next_pitch = Pitch::from_diatonic(sel_note->pitch.diatonic_index() + 2);
                    next_pitch.alter = key_sig.default_alter(next_pitch.step);
                    ed.add_pitch_to_selected_chord(next_pitch);
                }
            }
            ImGui::SameLine(0, 6);
            if (pill_button("To Rest", false, pal, ImVec2(half_w, 26), ed.theme))
            {
                ev = ed.selected_event();
                ed.push_undo();
                ev->is_rest = true;
                ev->notes.clear();
                ev->lyric.clear();
                ed.commit_visual_edit();
            }

            if (ed.selected_event_in_slur())
            {
                if (pill_button("Slur shorter", false, pal, ImVec2(half_w, 26), ed.theme))
                {
                    ed.move_selected_slur_end(-1);
                }
                ImGui::SameLine(0, 6);
                if (pill_button("Slur longer", false, pal, ImVec2(half_w, 26), ed.theme))
                {
                    ed.move_selected_slur_end(+1);
                }
            }

            card_divider(pal);
            row_label("Lyric", pal, 56.0f);
            ev = ed.selected_event(); // an edit above rebuilt the score
            if (ed.focus_lyric_input)
            {
                ImGui::SetKeyboardFocusHere();
                ed.focus_lyric_input = false;
            }
            const bool lyric_enter = ImGui::InputTextWithHint("##Lyric", "e.g. Jin- or bells", &ev->lyric,
                                                              ImGuiInputTextFlags_EnterReturnsTrue);
            track_continuous_edit(ed, ImGui::IsItemEdited());
            if (lyric_enter)
            {
                if (ed.navigate_note_event(+1))
                {
                    ed.focus_lyric_input = true;
                }
            }
            const float third_w = (inner_w - 10.0f) / 3.0f;
            if (pill_button("Prev", false, pal, ImVec2(third_w, 24), ed.theme))
            {
                ed.navigate_note_event(-1);
            }
            ImGui::SameLine(0, 5);
            if (pill_button("Next", false, pal, ImVec2(third_w, 24), ed.theme))
            {
                ed.navigate_note_event(+1);
            }
            ImGui::SameLine(0, 5);
            if (pill_button("Clear", false, pal, ImVec2(third_w, 24), ed.theme))
            {
                ev = ed.selected_event();
                if (!ev->lyric.empty())
                {
                    ed.push_undo();
                    ev->lyric.clear();
                    ed.commit_visual_edit();
                }
            }
        }

        card_divider(pal);
        auto& measure = ed.score.staves[ed.sel.staff_idx].measures[ed.sel.measure_idx];
        static const char* const kBarlines[] = {"Normal |",        "Double ||",     "Final |]",
                                                "Repeat Start |:", "Repeat End :|", "Repeat Both :|:"};
        row_label("Barline", pal, 64.0f);
        int barline_idx = static_cast<int>(measure.end_barline);
        if (ImGui::Combo("##Barline", &barline_idx, kBarlines, 6))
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
    }
    else
    {
        ImGui::TextColored(pal.text_muted, "Select a note or rest to inspect.");
    }
    end_card(pal, ed.theme);
}

void draw_score_card(EditorState& ed, const UiFonts& ui_fonts, const UiPalette& pal)
{
    section_heading("SCORE", pal, ui_fonts.sans_small);
    begin_card("ScoreCard", pal, ed.theme);
    row_label("Title", pal, 74.0f);
    track_continuous_edit(ed, ImGui::InputText("##Title", &ed.score.title));
    row_label("Subtitle", pal, 74.0f);
    track_continuous_edit(ed, ImGui::InputText("##Subtitle", &ed.score.subtitle));
    row_label("Composer", pal, 74.0f);
    track_continuous_edit(ed, ImGui::InputText("##Composer", &ed.score.composer));
    card_divider(pal);

    row_label("Time", pal, 74.0f);
    ImGui::SetNextItemWidth(52.0f);
    const bool num_changed = ImGui::InputInt("##TSNum", &ed.score.time_sig.num, 0, 0);
    ed.score.time_sig.num = std::clamp(ed.score.time_sig.num, 1, 24);
    track_continuous_edit(ed, num_changed);
    ImGui::SameLine(0, 5);
    ImGui::TextColored(pal.text_muted, "/");
    ImGui::SameLine(0, 5);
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
    ImGui::SetNextItemWidth(56.0f);
    if (ImGui::Combo("##TSDen", &den_idx, kDenLbls, 5))
    {
        ed.push_undo();
        ed.score.time_sig.den = kDens[den_idx];
        ed.commit_visual_edit();
    }

    row_label("Key", pal, 74.0f);
    static const char* const kMajorKeys[] = {"Cb (7b)", "Gb (6b)", "Db (5b)", "Ab (4b)", "Eb (3b)",
                                             "Bb (2b)", "F (1b)",  "C (0)",   "G (1#)",  "D (2#)",
                                             "A (3#)",  "E (4#)",  "B (5#)",  "F# (6#)", "C# (7#)"};
    int key_idx = std::clamp(ed.score.key_sig.fifths + 7, 0, 14);
    if (ImGui::Combo("##KeySig", &key_idx, kMajorKeys, 15))
    {
        ed.push_undo();
        ed.score.key_sig.fifths = key_idx - 7;
        ed.commit_visual_edit();
    }

    row_label("Paper", pal, 74.0f);
    int paper_idx = static_cast<int>(ed.paper_size);
    static const char* const kPapers[] = {"A4", "US Letter"};
    if (ImGui::Combo("##Paper", &paper_idx, kPapers, 2))
    {
        ed.paper_size = static_cast<PaperSize>(paper_idx);
        ed.layout_dirty = true;
    }
    end_card(pal, ed.theme);
}

void draw_display_card(EditorState& ed, const UiFonts& ui_fonts, const UiPalette& pal, UiActionRequests& actions)
{
    section_heading("DISPLAY", pal, ui_fonts.sans_small);
    begin_card("DisplayCard", pal, ed.theme);
    if (toggle_switch_row("Dark Paper", &ed.dark_paper, pal, ed.theme))
    {
        ed.layout_dirty = true;
    }
    card_divider(pal);
    if (toggle_switch_row("Display VSync", &ed.vsync, pal, ed.theme))
    {
        actions.vsync_changed = true;
    }
    card_divider(pal);
    toggle_switch_row("Idle Power-Save", &ed.power_save_idle, pal, ed.theme);
    card_divider(pal);
    toggle_switch_row("Live File Reload", &ed.watch_file, pal, ed.theme);
    end_card(pal, ed.theme);
}

void draw_staves_card(EditorState& ed, const UiFonts& ui_fonts, const UiPalette& pal)
{
    section_heading("STAVES", pal, ui_fonts.sans_small);
    begin_card("StavesCard", pal, ed.theme);
    static const char* const kClefNames[] = {"Treble", "Bass", "Alto", "Tenor"};
    for (size_t staff_idx = 0; staff_idx < ed.score.staves.size(); ++staff_idx)
    {
        if (staff_idx > 0)
        {
            card_divider(pal);
        }
        ImGui::PushID(static_cast<int>(staff_idx));
        auto& staff = ed.score.staves[staff_idx];

        row_label("Staff", pal, 56.0f);
        track_continuous_edit(ed, ImGui::InputText("##StName", &staff.name));

        row_label("Clef", pal, 56.0f);
        int clef_idx = static_cast<int>(staff.clef);
        if (ImGui::Combo("##StClef", &clef_idx, kClefNames, 4))
        {
            ed.push_undo();
            staff.clef = static_cast<Clef>(clef_idx);
            if (staff_idx == 0)
            {
                ed.score.default_clef = staff.clef;
            }
            ed.commit_visual_edit();
        }

        row_label("Voice", pal, 56.0f);
        int voice_idx = static_cast<int>(staff.instrument);
        if (ImGui::Combo("##StVoice", &voice_idx, kInstrumentNames, 6))
        {
            ed.push_undo();
            staff.instrument = static_cast<InstrumentPreset>(voice_idx);
            ed.commit_visual_edit();
        }
        if (ed.score.staves.size() > 1)
        {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 56.0f);
            if (ImGui::SmallButton("Remove"))
            {
                ed.remove_staff(staff_idx);
                ImGui::PopID();
                break;
            }
        }
        ImGui::PopID();
    }

    card_divider(pal);
    const float inner_w = ImGui::GetContentRegionAvail().x - 20.0f;
    const float half_w = (inner_w - 6.0f) * 0.5f;
    if (pill_button("+ Treble", false, pal, ImVec2(half_w, 26), ed.theme))
    {
        ed.add_staff(Clef::Treble);
    }
    ImGui::SameLine(0, 6);
    if (pill_button("+ Bass", false, pal, ImVec2(half_w, 26), ed.theme))
    {
        ed.add_staff(Clef::Bass);
    }
    end_card(pal, ed.theme);
}

} // namespace

void draw_inspector_panel(EditorState& ed, const UiFonts& ui_fonts, const UiPalette& pal, UiActionRequests& actions)
{
    ImGui::Begin("Inspector");
    draw_selection_card(ed, ui_fonts, pal);
    draw_score_card(ed, ui_fonts, pal);
    draw_display_card(ed, ui_fonts, pal, actions);
    draw_staves_card(ed, ui_fonts, pal);
    ImGui::End();
}

void draw_source_panel(EditorState& ed, const UiFonts& ui_fonts, const UiPalette& pal)
{
    ImGui::Begin("Source (.takt)");

    // One compact toolbar row so the text gets the room (Apple HIG / GNOME HIG: frequent actions in
    // the bar, status at its trailing end, reference material in a popover; the font size lives in
    // the View menu and on Ctrl+Plus/Minus).
    const double now_sec = ImGui::GetTime();
    if (pill_button("Soft Wrap", ed.source_soft_wrap, pal, ImVec2(0, 0), ed.theme))
    {
        ed.source_soft_wrap = !ed.source_soft_wrap;
    }
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Wrap long lines at the panel width (Alt+Z)");
    }
    ImGui::SameLine();
    if (pill_button("Format", false, pal, ImVec2(0, 0), ed.theme))
    {
        ed.format_source(now_sec);
    }
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Canonical formatting; keeps comments and line breaks (Ctrl+Shift+F)");
    }
    ImGui::SameLine();

    // Trailing end: status (click an error to scroll to it), then the syntax reference button.
    const ImGuiStyle& style = ImGui::GetStyle();
    const float help_w = ImGui::CalcTextSize("?").x + style.FramePadding.x * 2.0f + 8.0f;
    const float row_end = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
    const float status_x = ImGui::GetCursorPosX() + 12.0f;
    const float status_max_w = std::max(0.0f, row_end - help_w - style.ItemSpacing.x - status_x);
    std::string status;
    const bool has_error = !ed.source_errors.empty();
    if (has_error)
    {
        const auto& err = ed.source_errors.front();
        status = "Line " + std::to_string(err.line) + ":" + std::to_string(err.col) + ": " + err.message;
    }
    else
    {
        const int measures = ed.score.measure_count();
        const size_t staves = ed.score.staves.size();
        status = "Valid  ·  " + std::to_string(measures) + (measures == 1 ? " measure" : " measures") + "  ·  " +
                 std::to_string(staves) + (staves == 1 ? " staff" : " staves");
    }
    const float status_w = std::min(ImGui::CalcTextSize(status.c_str()).x, status_max_w);
    const float row_y = ImGui::GetCursorPosY();
    ImGui::SetCursorPosX(std::max(status_x, row_end - help_w - style.ItemSpacing.x - status_w));
    const ImVec2 status_pos = ImGui::GetCursorPos();
    ImGui::AlignTextToFramePadding();
    text_fitted(status, status_max_w, has_error ? pal.danger : pal.success);
    if (has_error)
    {
        // Clickable like a link: scrolls the editor to the error; the full message is in the tooltip.
        ImGui::SetCursorPos(status_pos);
        if (ImGui::InvisibleButton("##SourceStatus", ImVec2(std::max(1.0f, status_w), ImGui::GetFrameHeight())))
        {
            ed.source_scroll_to_line = std::max(0, ed.source_errors.front().line - 1);
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("%s\nClick to show the line", status.c_str());
        }
    }
    ImGui::SetCursorPos(ImVec2(row_end - help_w, row_y));
    if (pill_button("?", false, pal, ImVec2(help_w, 0), ed.theme))
    {
        ImGui::OpenPopup("##SyntaxReference");
    }
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Syntax reference");
    }
    if (ImGui::BeginPopup("##SyntaxReference"))
    {
        ImGui::TextDisabled("SYNTAX REFERENCE");
        ImGui::Spacing();
        ImGui::PushFont(ui_fonts.mono);
        ImGui::TextUnformatted("Notes:    C4/4 D#4/8 Bb3/2. F=4/4   (sticky octave & duration)\n"
                               "Chords:   [C4 E4 G4]/2              Rests: r/4, R (whole bar)\n"
                               "Lyrics:   C4/4 \"Al-\" D4/4 \"le\"      (trailing '-' centers hyphen)\n"
                               "Triplets: 3{C4/8 D4/8 E4/8}         Ties: C4/2~ C4/4\n"
                               "Slurs:    (C4/4 D4/4 E4/4)          Artic: ! stacc ^ acc _ ten @ ferm\n"
                               "Dynamics: \\pp \\p \\mp \\mf \\f \\ff    Changes: @time(3/4) @key(G) @clef(bass)");
        ImGui::PopFont();
        ImGui::EndPopup();
    }

    handle_source_font_keys(ed);
    if (ImGui::Shortcut(ImGuiMod_Alt | ImGuiKey_Z, ImGuiInputFlags_RouteGlobal))
    {
        ed.source_soft_wrap = !ed.source_soft_wrap;
    }
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_F, ImGuiInputFlags_RouteGlobal))
    {
        ed.format_source(now_sec);
    }

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    CodeEditorOptions editor_opts;
    editor_opts.soft_wrap = ed.source_soft_wrap;
    editor_opts.text_replaced = ed.source_text_replaced;
    editor_opts.focused_out = &ed.source_editor_focused;
    editor_opts.font_px = ed.source_font_px;
    editor_opts.scroll_to_line = ed.source_scroll_to_line;
    ed.source_text_replaced = false;
    ed.source_scroll_to_line = -1;
    const std::string text_before = ed.takt_source; // for the undo step if this frame's keystroke edits it
    if (render_takt_code_editor("##TaktSource", ed.takt_source, ed.source_analysis, ui_fonts.mono, ed.theme, pal,
                                ImVec2(avail.x, std::max(120.0f, avail.y - 4.0f)), editor_opts))
    {
        ed.record_source_typing(text_before, now_sec);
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

    ImGui::SetNextWindowSize(ImVec2(500, 0), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Export Sheet", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        return;
    }

    static const char* const kFmtLabels[] = {"PDF", "SVG", "PNG", "JPG", "MP3", ".takt"};

    if (segmented_control("ExportFmt", kFmtLabels, kExportFormatCount, &ed.export_format_idx, pal, ed.theme, 32.0f))
    {
        ed.export_path = replace_extension(ed.export_path, kExportFormatExts[ed.export_format_idx]);
    }

    ImGui::Spacing();
    ImGui::SetNextItemWidth(356.0f);
    ImGui::InputText("File", &ed.export_path);
    ImGui::SameLine();
    if (pill_button("Browse...", false, pal, ImVec2(84, 0), ed.theme))
    {
        actions.export_browse_dialog = true;
    }

    if (ed.export_format_idx == kExportPng || ed.export_format_idx == kExportJpg)
    {
        ImGui::SliderFloat("DPI", &ed.export_dpi, 96.0f, 360.0f, "%.0f DPI");
    }
    if (ed.export_format_idx == kExportJpg)
    {
        ImGui::SliderInt("JPG Quality", &ed.export_jpg_quality, 50, 100);
    }
    if (ed.export_format_idx == kExportSvg || ed.export_format_idx == kExportPng)
    {
        ImGui::Checkbox("Transparent Background", &ed.export_transparent);
    }
    if (ed.export_format_idx == kExportSvg || ed.export_format_idx == kExportPng || ed.export_format_idx == kExportJpg)
    {
        ImGui::Checkbox("Stitch Multi-Page Into Single File", &ed.export_stitch_pages);
    }
    if (ed.export_format_idx == kExportMp3)
    {
        static const int kBitrates[] = {128, 192, 256, 320};
        static const char* const kBitrateLabels[] = {"128 kbps", "192 kbps", "256 kbps", "320 kbps"};
        int br_idx = 1;
        for (int i = 0; i < 4; ++i)
        {
            if (ed.export_mp3_bitrate == kBitrates[i])
            {
                br_idx = i;
            }
        }
        if (ImGui::Combo("Bitrate", &br_idx, kBitrateLabels, 4))
        {
            ed.export_mp3_bitrate = kBitrates[br_idx];
        }

        static const int kRates[] = {44100, 48000};
        static const char* const kRateLabels[] = {"44.1 kHz", "48 kHz"};
        int sr_idx = (ed.export_mp3_sample_rate == 48000) ? 1 : 0;
        if (ImGui::Combo("Sample Rate", &sr_idx, kRateLabels, 2))
        {
            ed.export_mp3_sample_rate = kRates[sr_idx];
        }
    }

    ImGui::Spacing();
    if (pill_button("Export", true, pal, ImVec2(120, 30), ed.theme))
    {
        std::string err;
        bool ok = false;
        std::vector<std::string> written_files;
        if (ed.export_format_idx == kExportMp3)
        {
            ok = export_mp3(ed.export_path, ed.score, ed.export_mp3_bitrate, ed.export_mp3_sample_rate, &err);
        }
        else if (ed.export_format_idx == kExportTakt)
        {
            ok = save_takt_source(ed.export_path, ed.takt_source, &err);
        }
        else
        {
            const SheetLayout exp_layout = layout_score(ed.score, music_fonts, build_layout_options(ed));
            switch (ed.export_format_idx)
            {
            case kExportPdf:
                ok = export_pdf(ed.export_path, exp_layout, music_fonts, &err);
                break;
            case kExportSvg:
                ok = export_svg(ed.export_path, exp_layout, music_fonts, -1, ed.export_transparent, &err,
                                ed.export_stitch_pages, &written_files);
                break;
            case kExportPng:
                ok = export_png(ed.export_path, exp_layout, music_fonts, ed.export_dpi, ed.export_transparent, -1, &err,
                                ed.export_stitch_pages, &written_files);
                break;
            case kExportJpg:
                ok = export_jpg(ed.export_path, exp_layout, music_fonts, ed.export_dpi, ed.export_jpg_quality, -1, &err,
                                ed.export_stitch_pages, &written_files);
                break;
            default:
                break;
            }
        }
        if (ok)
        {
            if (written_files.size() > 1)
            {
                ed.set_status("Exported " + std::to_string(written_files.size()) + " pages (" + written_files.front() +
                                  " .. " + path_to_utf8(utf8_to_path(written_files.back()).filename()) + ")",
                              now_sec, 4.5);
            }
            else
            {
                ed.set_status("Exported " + ed.export_path, now_sec, 4.5);
            }
            ImGui::CloseCurrentPopup();
        }
        else
        {
            ed.set_status("Export error: " + err, now_sec, 5.0);
        }
    }
    ImGui::SameLine();
    if (pill_button("Cancel", false, pal, ImVec2(96, 30), ed.theme))
    {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace takt::ui
