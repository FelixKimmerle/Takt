#include "sheet_viewport.hpp"

#include "export.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>

namespace takt::ui
{
namespace
{

void draw_context_menu(EditorState& ed)
{
    if (!ImGui::BeginPopup("##SheetContext"))
    {
        return;
    }
    if (ed.selected_note())
    {
        if (ImGui::MenuItem("Sharp (#)"))
        {
            ed.set_selected_accidental(+1);
        }
        if (ImGui::MenuItem("Flat (b)"))
        {
            ed.set_selected_accidental(-1);
        }
        if (ImGui::MenuItem("Natural (=)"))
        {
            ed.set_selected_accidental(0, true);
        }
        if (ImGui::MenuItem("No Accidental", nullptr, false, ed.selected_note_has_accidental()))
        {
            ed.clear_selected_accidental();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Toggle Tie (~)"))
        {
            toggle_tie(ed);
        }
        if (ImGui::MenuItem("Toggle Slur"))
        {
            ed.toggle_selected_slur();
        }
        if (ed.selected_event_in_slur())
        {
            if (ImGui::MenuItem("Extend Slur", "Shift+Right"))
            {
                ed.move_selected_slur_end(+1);
            }
            if (ImGui::MenuItem("Shorten Slur", "Shift+Left"))
            {
                ed.move_selected_slur_end(-1);
            }
        }
        if (ImGui::MenuItem("Stack Third Above"))
        {
            const auto* sel_note = ed.selected_note();
            const auto key_sig = ed.score.effective_key(ed.sel.staff_idx, ed.sel.measure_idx);
            Pitch next_pitch = Pitch::from_diatonic(sel_note->pitch.diatonic_index() + 2);
            next_pitch.alter = key_sig.default_alter(next_pitch.step);
            ed.add_pitch_to_selected_chord(next_pitch);
        }
        if (ImGui::MenuItem("Edit Lyric...", "Ctrl+L"))
        {
            ed.focus_lyric_input = true;
        }
        if (Event* sel_ev = ed.selected_event(); sel_ev && !sel_ev->lyric.empty())
        {
            if (ImGui::MenuItem("Clear Lyric"))
            {
                ed.push_undo();
                sel_ev->lyric.clear();
                ed.commit_visual_edit();
            }
        }
        ImGui::Separator();
    }
    if (ed.selected_event())
    {
        if (ImGui::MenuItem("Toggle Dot (.)"))
        {
            ed.toggle_selected_dot();
        }
        if (ImGui::MenuItem("Toggle Triplet (3)"))
        {
            ed.toggle_selected_triplet();
        }
        if (ImGui::MenuItem("Delete Event"))
        {
            ed.delete_selected();
        }
        ImGui::Separator();
    }
    if (ImGui::MenuItem("Add Measure After"))
    {
        ed.add_measure(true);
    }
    if (ImGui::MenuItem("Delete Measure"))
    {
        ed.delete_selected_measure();
    }
    ImGui::EndPopup();
}

// Moves the playback cursor (and the point Stop returns to) without touching the score.
void set_playback_position(EditorState& ed, Synthesizer& synth, double beat)
{
    synth.seek_beat(beat);
    ed.play_start_beat = beat;
    ed.follow_playhead = true;
}

// Selects every event whose box intersects the rectangle (page points). With `add`, extends the
// current multi-selection instead of replacing it.
void finish_rect_selection(EditorState& ed, const SheetLayout& layout, size_t page_idx, float x0, float y0, float x1,
                           float y1, bool add)
{
    if (!add)
    {
        ed.multi_sel.clear();
    }
    for (const auto& eh : layout.events)
    {
        if (eh.page_idx == page_idx && eh.x1 >= x0 && eh.x0 <= x1 && eh.y1 >= y0 && eh.y0 <= y1)
        {
            ed.add_to_multi_selection(eh.staff_idx, eh.measure_idx, eh.event_idx);
        }
    }
    ed.sort_multi_selection();
    if (ed.multi_sel.size() > 1)
    {
        ed.set_status(std::to_string(ed.multi_sel.size()) + " notes selected", ImGui::GetTime(), 2.0);
    }
}

void toggle_playback(EditorState& ed, Synthesizer& synth)
{
    if (synth.is_playing())
    {
        synth.pause();
        return;
    }
    ed.play_start_beat = synth.current_beat();
    ed.follow_playhead = true;
    synth.play();
}

// Stop returns to where playback was started (like a DAW), not to the beginning.
void stop_playback(EditorState& ed, Synthesizer& synth)
{
    synth.stop();
    synth.seek_beat(ed.play_start_beat);
}

// Position readout for the transport bar: "Bar 5 / 40 · Beat 2.5".
std::string playback_position_label(const SheetLayout& layout, int measure_count, double beat)
{
    int bar = 1;
    double beat_in_bar = beat;
    for (const auto& mh : layout.measures)
    {
        if (mh.staff_idx == 0 && beat >= mh.beat_start - 1e-6)
        {
            bar = static_cast<int>(mh.measure_idx) + 1;
            beat_in_bar = beat - mh.beat_start;
        }
    }
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Bar %d / %d  ·  Beat %.1f", bar, std::max(1, measure_count), beat_in_bar + 1.0);
    return buf;
}

// Floating transport + zoom bar at the bottom of the sheet, drawn as a flat card like the panels.
void draw_transport_bar(EditorState& ed, Synthesizer& synth, const SheetLayout& layout, const UiPalette& pal,
                        ImVec2 win_pos, ImVec2 win_size, double cur_beat)
{
    constexpr float kBarW = 404.0f;
    constexpr float kBarH = 44.0f;
    constexpr float kBtn = 30.0f;
    if (win_size.x < kBarW + 24.0f || win_size.y < 160.0f)
    {
        return;
    }
    const ImVec2 bar_pos(std::floor(win_pos.x + (win_size.x - kBarW) * 0.5f), win_pos.y + win_size.y - kBarH - 16.0f);
    ImGui::SetNextWindowPos(bar_pos);
    ImGui::SetNextWindowSize(ImVec2(kBarW, kBarH));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
    ImGui::Begin("##TransportBar", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoScrollWithMouse);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    draw_card_surface(dl, bar_pos, ImVec2(bar_pos.x + kBarW, bar_pos.y + kBarH), pal, ed.theme, 12.0f);

    const float btn_y = (kBarH - kBtn) * 0.5f;
    auto tooltip = [](const char* text)
    {
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
        {
            ImGui::SetTooltip("%s", text);
        }
    };

    ImGui::SetCursorPos(ImVec2(7.0f, btn_y));
    if (icon_button("ToStart", Icon::ToStart, false, pal, kBtn))
    {
        set_playback_position(ed, synth, 0.0);
    }
    tooltip("Back to start (Home)");
    ImGui::SameLine(0, 4);
    if (icon_button("PlayPause", synth.is_playing() ? Icon::Pause : Icon::Play, true, pal, kBtn))
    {
        toggle_playback(ed, synth);
    }
    tooltip("Play / Pause (Space)");
    ImGui::SameLine(0, 4);
    if (icon_button("Stop", Icon::Stop, false, pal, kBtn))
    {
        stop_playback(ed, synth);
    }
    tooltip("Stop and return to the start point (middle-click a note to set it)");

    ImGui::SameLine(0, 12);
    ImGui::SetCursorPosY((kBarH - ImGui::GetTextLineHeight()) * 0.5f);
    ImGui::TextColored(pal.text_muted, "%s",
                       playback_position_label(layout, ed.score.measure_count(), cur_beat).c_str());

    // Zoom cluster, right-aligned behind a hairline divider
    const float zoom_x = kBarW - 7.0f - kBtn * 2.0f - 56.0f - 8.0f;
    dl->AddLine(ImVec2(bar_pos.x + zoom_x - 9.0f, bar_pos.y + 11.0f),
                ImVec2(bar_pos.x + zoom_x - 9.0f, bar_pos.y + kBarH - 11.0f),
                ImGui::ColorConvertFloat4ToU32(pal.border), 1.0f);
    ImGui::SetCursorPos(ImVec2(zoom_x, btn_y));
    if (icon_button("ZoomOut", Icon::Minus, false, pal, kBtn))
    {
        ed.zoom = std::clamp(ed.zoom - 0.15f, EditorState::kMinZoom, EditorState::kMaxZoom);
    }
    tooltip("Zoom out (Ctrl+- / Ctrl+Scroll)");
    ImGui::SameLine(0, 4);
    char zoom_lbl[16];
    std::snprintf(zoom_lbl, sizeof(zoom_lbl), "%.0f%%", ed.zoom * 100.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 7.0f);
    if (ImGui::Button(zoom_lbl, ImVec2(56.0f, kBtn)))
    {
        ed.zoom = EditorState::kDefaultZoom;
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    tooltip("Reset zoom (Ctrl+0) · Fit width (Ctrl+9)");
    ImGui::SameLine(0, 4);
    if (icon_button("ZoomIn", Icon::Plus, false, pal, kBtn))
    {
        ed.zoom = std::clamp(ed.zoom + 0.15f, EditorState::kMinZoom, EditorState::kMaxZoom);
    }
    tooltip("Zoom in (Ctrl++ / Ctrl+Scroll)");

    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}

} // namespace

PageTextureCache::~PageTextureCache()
{
    clear();
}

void PageTextureCache::clear()
{
    for (auto& pt : pages_)
    {
        if (pt.tex)
        {
            SDL_DestroyTexture(pt.tex);
        }
    }
    pages_.clear();
}

void PageTextureCache::rebuild(SDL_Renderer* renderer, const SheetLayout& layout, const FontBundle& fonts,
                               float render_dpi)
{
    clear();
    pages_.reserve(layout.pages.size());
    for (const auto& page : layout.pages)
    {
        ImageRGBA img = rasterize_page(page, fonts, render_dpi, /*transparent_bg=*/false);
        SDL_Texture* tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                                             static_cast<int>(img.width), static_cast<int>(img.height));
        if (tex)
        {
            SDL_UpdateTexture(tex, nullptr, img.pixels.data(), static_cast<int>(img.width * 4u));
            SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
        }
        pages_.push_back(PageTexture{tex, img.width, img.height, page.width_pt, page.height_pt});
    }
}

void handle_global_shortcuts(EditorState& ed, Synthesizer& synth, double now_sec, UiActionRequests& actions)
{
    const ImGuiIO& io = ImGui::GetIO();
    const bool ctrl = io.KeyCtrl;
    const bool shift = io.KeyShift;

    // Undo/redo also works while typing in the Source panel (it shares the document history);
    // other text fields (title, lyrics) keep their own.
    if (!io.WantTextInput || ed.source_editor_focused)
    {
        const bool undo_key = ctrl && !shift && ImGui::IsKeyPressed(ImGuiKey_Z);
        const bool redo_key = ctrl && ((shift && ImGui::IsKeyPressed(ImGuiKey_Z)) || ImGui::IsKeyPressed(ImGuiKey_Y));
        if (undo_key && ed.undo())
        {
            ed.set_status("Undo", now_sec, 1.5);
        }
        else if (redo_key && ed.redo())
        {
            ed.set_status("Redo", now_sec, 1.5);
        }
        if (undo_key || redo_key)
        {
            return;
        }
        // Fit to width works while typing in the Source panel too (Ctrl+9 types nothing there).
        if (ctrl && (ImGui::IsKeyPressed(ImGuiKey_9, false) || ImGui::IsKeyPressed(ImGuiKey_Keypad9, false)))
        {
            ed.request_fit_width = true;
            return;
        }
    }
    if (io.WantTextInput)
    {
        return;
    }

    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_S, false))
    {
        actions.save_file_quick = true;
    }
    else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_L, false))
    {
        if (ed.selected_note())
        {
            ed.focus_lyric_input = true;
        }
    }
    else if (ctrl && (ImGui::IsKeyPressed(ImGuiKey_Equal) || ImGui::IsKeyPressed(ImGuiKey_KeypadAdd)))
    {
        ed.zoom = std::clamp(ed.zoom + 0.15f, EditorState::kMinZoom, EditorState::kMaxZoom);
    }
    else if (ctrl && (ImGui::IsKeyPressed(ImGuiKey_Minus) || ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract)))
    {
        ed.zoom = std::clamp(ed.zoom - 0.15f, EditorState::kMinZoom, EditorState::kMaxZoom);
    }
    else if (ctrl && (ImGui::IsKeyPressed(ImGuiKey_0, false) || ImGui::IsKeyPressed(ImGuiKey_Keypad0, false)))
    {
        ed.zoom = EditorState::kDefaultZoom;
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_Space, false))
    {
        toggle_playback(ed, synth);
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_Home, false))
    {
        set_playback_position(ed, synth, 0.0);
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
    {
        ed.clear_multi_selection();
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
    {
        if (shift)
        {
            ed.move_selected_slur_end(-1);
        }
        else
        {
            ed.navigate_event(-1);
        }
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
    {
        if (shift)
        {
            ed.move_selected_slur_end(+1);
        }
        else
        {
            ed.navigate_event(+1);
        }
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
    {
        if (shift)
        {
            ed.transpose_selected_chromatic(+1);
        }
        else
        {
            ed.transpose_selected_diatonic(+1);
        }
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
    {
        if (shift)
        {
            ed.transpose_selected_chromatic(-1);
        }
        else
        {
            ed.transpose_selected_diatonic(-1);
        }
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false))
    {
        ed.delete_selected();
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_1, false))
    {
        ed.set_selected_duration(DurationBase::Whole);
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_2, false))
    {
        ed.set_selected_duration(DurationBase::Half);
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_3, false))
    {
        if (ctrl)
        {
            ed.toggle_selected_triplet();
        }
        else
        {
            ed.set_selected_duration(DurationBase::Quarter);
        }
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_4, false))
    {
        ed.set_selected_duration(DurationBase::Eighth);
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_5, false))
    {
        ed.set_selected_duration(DurationBase::Sixteenth);
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_6, false))
    {
        ed.set_selected_duration(DurationBase::ThirtySecond);
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_Period, false))
    {
        ed.toggle_selected_dot();
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_T, false))
    {
        toggle_tie(ed);
    }
    else if (!ctrl && ImGui::IsKeyPressed(ImGuiKey_S, false))
    {
        ed.toggle_selected_slur();
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_R, false))
    {
        const size_t staff_idx = ed.sel.valid ? ed.sel.staff_idx : 0;
        const size_t measure_idx = ed.sel.valid ? ed.sel.measure_idx : 0;
        const size_t insert_idx = ed.sel.valid ? (ed.sel.event_idx + 1) : 0;
        ed.insert_event_at(staff_idx, measure_idx, insert_idx, Pitch{}, /*is_rest=*/true, /*stack_chord=*/false);
    }
    else if (!ctrl)
    {
        static constexpr std::pair<ImGuiKey, Step> kNoteKeys[] = {
            {ImGuiKey_C, Step::C}, {ImGuiKey_D, Step::D}, {ImGuiKey_E, Step::E}, {ImGuiKey_F, Step::F},
            {ImGuiKey_G, Step::G}, {ImGuiKey_A, Step::A}, {ImGuiKey_B, Step::B},
        };
        for (const auto& [key, step] : kNoteKeys)
        {
            if (ImGui::IsKeyPressed(key, false))
            {
                const size_t staff_idx = ed.sel.valid ? ed.sel.staff_idx : 0;
                const size_t measure_idx = ed.sel.valid ? ed.sel.measure_idx : 0;
                const Clef clef = ed.score.effective_clef(staff_idx, measure_idx);
                const KeySignature key_sig = ed.score.effective_key(staff_idx, measure_idx);
                int octave = (clef == Clef::Bass) ? 3 : 4;
                if (auto* sel_note = ed.selected_note())
                {
                    octave = sel_note->pitch.octave;
                }
                const Pitch pitch{step, octave, key_sig.default_alter(step), false};
                const size_t insert_idx = ed.sel.valid ? (ed.sel.event_idx + 1) : 0;
                ed.insert_event_at(staff_idx, measure_idx, insert_idx, pitch, /*is_rest=*/false,
                                   /*stack_chord=*/shift);
                break;
            }
        }
    }
}

namespace
{

// Maps page coordinates (points) of one displayed page to screen pixels.
struct PageView
{
    size_t page_idx = 0;
    ImVec2 origin;         // screen position of the page's top-left corner
    float pt_to_ui = 1.0f; // zoom
    ImDrawList* draw_list = nullptr;

    ImVec2 to_screen(float x_pt, float y_pt) const
    {
        return ImVec2(origin.x + x_pt * pt_to_ui, origin.y + y_pt * pt_to_ui);
    }
};

// What the mouse is over on one page.
struct PageHover
{
    const MeasureHit* measure = nullptr;
    const EventHit* event = nullptr;
    size_t note_idx = 0;
};

constexpr float kClickSlopSqrPx = 16.0f; // a drag shorter than 4 px counts as a click

ImU32 to_u32(const ImVec4& c, float alpha_scale = 1.0f)
{
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, c.w * alpha_scale));
}

ImU32 accent_alpha(const UiPalette& pal, float alpha)
{
    return ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, alpha));
}

// The measure whose staff (plus some room above and below) contains the point.
const MeasureHit* measure_at(const SheetLayout& layout, size_t page_idx, float x_pt, float y_pt)
{
    for (const auto& mh : layout.measures)
    {
        if (mh.page_idx == page_idx && x_pt >= mh.x0 && x_pt <= mh.x1 && y_pt >= mh.y_top - 4.0f * mh.sp &&
            y_pt <= mh.y_bottom + 4.0f * mh.sp)
        {
            return &mh;
        }
    }
    return nullptr;
}

PageHover find_hover(const SheetLayout& layout, size_t page_idx, float x_pt, float y_pt)
{
    PageHover hover;
    hover.measure = measure_at(layout, page_idx, x_pt, y_pt);
    float best_dist = 1e9f;
    auto consider = [&](const EventHit& eh, float cx, float cy, size_t note_idx)
    {
        const float dist = std::hypot(x_pt - cx, y_pt - cy);
        if (dist < best_dist)
        {
            best_dist = dist;
            hover.event = &eh;
            hover.note_idx = note_idx;
        }
    };
    for (const auto& eh : layout.events)
    {
        if (eh.page_idx != page_idx || x_pt < eh.x0 - 4.0f || x_pt > eh.x1 + 4.0f || y_pt < eh.y0 - 4.0f ||
            y_pt > eh.y1 + 4.0f)
        {
            continue;
        }
        if (eh.notes.empty())
        {
            consider(eh, eh.x_center, 0.5f * (eh.y0 + eh.y1), 0);
        }
        for (const auto& nh : eh.notes)
        {
            consider(eh, nh.cx, nh.cy, nh.note_idx);
        }
    }
    return hover;
}

// Staff position (half staff spaces above the bottom line) under a y coordinate.
int staff_pos_at(const MeasureHit& mh, float y_pt)
{
    return std::clamp(static_cast<int>(std::lround((mh.y_bottom - y_pt) / (0.5f * mh.sp))), -8, 16);
}

void select_hit(EditorState& ed, const EventHit& eh, size_t note_idx)
{
    ed.sel = {true, eh.staff_idx, eh.measure_idx, eh.event_idx, note_idx};
}

void draw_event_box(const PageView& view, const EventHit& eh, const UiPalette& pal, float outline_px)
{
    const ImVec2 r0 = view.to_screen(eh.x0 - 2.0f, eh.y0 - 2.0f);
    const ImVec2 r1 = view.to_screen(eh.x1 + 2.0f, eh.y1 + 2.0f);
    view.draw_list->AddRectFilled(r0, r1, to_u32(pal.accent_soft), 4.0f);
    view.draw_list->AddRect(r0, r1, to_u32(pal.accent), 4.0f, 0, outline_px);
}

// Paper shadow, page texture and border. Returns whether the page image is hovered.
bool draw_page(const PageView& view, const PageTexture& ptex, ImVec2 size, const UiPalette& pal)
{
    const ImVec2 p0 = view.origin;
    const ImVec2 p1(p0.x + size.x, p0.y + size.y);
    view.draw_list->AddRectFilled(ImVec2(p0.x - 2, p0.y + 4), ImVec2(p1.x + 2, p1.y + 10),
                                  to_u32(pal.page_shadow, 0.45f), 7.0f);
    view.draw_list->AddRectFilled(ImVec2(p0.x, p0.y + 2), ImVec2(p1.x, p1.y + 5), to_u32(pal.page_shadow), 5.0f);
    if (ptex.tex)
    {
        ImGui::Image(reinterpret_cast<ImTextureID>(ptex.tex), size);
    }
    else
    {
        ImGui::Dummy(size);
    }
    view.draw_list->AddRect(p0, p1, to_u32(pal.border), 3.0f);
    return ImGui::IsItemHovered();
}

void draw_selection_overlays(const EditorState& ed, const SheetLayout& layout, const PageView& view,
                             const UiPalette& pal)
{
    for (const auto& eh : layout.events)
    {
        if (eh.page_idx != view.page_idx)
        {
            continue;
        }
        const bool is_primary = ed.sel.valid && eh.staff_idx == ed.sel.staff_idx &&
                                eh.measure_idx == ed.sel.measure_idx && eh.event_idx == ed.sel.event_idx;
        if (is_primary)
        {
            draw_event_box(view, eh, pal, 1.5f);
            if (ed.sel.note_idx < eh.notes.size())
            {
                const auto& nh = eh.notes[ed.sel.note_idx];
                view.draw_list->AddCircle(view.to_screen(nh.cx, nh.cy),
                                          std::max(nh.radius_x, nh.radius_y) * view.pt_to_ui * 1.25f,
                                          to_u32(pal.accent), 20, 2.0f);
            }
        }
        else if (ed.has_multi_selection() && ed.is_event_selected(eh.staff_idx, eh.measure_idx, eh.event_idx))
        {
            draw_event_box(view, eh, pal, 1.0f);
        }
    }
}

// Draws the rubber band while the left button is held; on release selects the enclosed events, or
// (for a plain click on empty space) moves the playback position to the clicked measure.
void update_rect_selection(EditorState& ed, Synthesizer& synth, const SheetLayout& layout, const PageView& view,
                           const UiPalette& pal)
{
    if (!ed.rect_selecting || ed.rect_page != view.page_idx)
    {
        return;
    }
    const ImVec2 a = view.to_screen(ed.rect_x0_pt, ed.rect_y0_pt);
    const ImVec2 b = ImGui::GetMousePos();
    const ImVec2 r0(std::min(a.x, b.x), std::min(a.y, b.y));
    const ImVec2 r1(std::max(a.x, b.x), std::max(a.y, b.y));
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        view.draw_list->AddRectFilled(r0, r1, to_u32(pal.accent_soft), 3.0f);
        view.draw_list->AddRect(r0, r1, to_u32(pal.accent), 3.0f, 0, 1.0f);
        return;
    }

    ed.rect_selecting = false;
    const ImGuiIO& io = ImGui::GetIO();
    if (io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] >= kClickSlopSqrPx)
    {
        const auto to_pt = [&](float px, float origin)
        {
            return (px - origin) / view.pt_to_ui;
        };
        finish_rect_selection(ed, layout, view.page_idx, to_pt(r0.x, view.origin.x), to_pt(r0.y, view.origin.y),
                              to_pt(r1.x, view.origin.x), to_pt(r1.y, view.origin.y), io.KeyCtrl);
        return;
    }
    ed.clear_multi_selection();
    if (const MeasureHit* mh = measure_at(layout, view.page_idx, ed.rect_x0_pt, ed.rect_y0_pt))
    {
        set_playback_position(ed, synth, mh->beat_start);
    }
}

// Scrolls the sheet to the playhead (screen y range), unless the user scrolled away from it.
void follow_playhead(EditorState& ed, float top, float bottom, bool user_scrolled)
{
    const float win_top = ImGui::GetWindowPos().y + 30.0f;
    const float win_bot = ImGui::GetWindowPos().y + ImGui::GetWindowHeight() - 30.0f;
    if (top >= win_top && bottom <= win_bot)
    {
        ed.follow_playhead = true;
        return;
    }
    if (user_scrolled)
    {
        ed.follow_playhead = false;
    }
    if (ed.follow_playhead)
    {
        ed.follow_scroll_y = std::clamp(ImGui::GetScrollY() + (top - win_top) - 40.0f, 0.0f, ImGui::GetScrollMaxY());
        ImGui::SetScrollY(ed.follow_scroll_y);
    }
}

// Glow on sounding notes and the playhead line, which the sheet follows while playing.
void draw_playback_overlay(EditorState& ed, const SheetLayout& layout, const PageView& view, const UiPalette& pal,
                           double cur_beat, float ph_x, float ph_y0, float ph_y1, bool playing, bool user_scrolled)
{
    for (const auto& eh : layout.events)
    {
        if (eh.page_idx != view.page_idx || eh.is_rest || cur_beat < eh.beat_start - 1e-4 ||
            cur_beat >= eh.beat_end - 1e-4)
        {
            continue;
        }
        for (const auto& nh : eh.notes)
        {
            const ImVec2 center = view.to_screen(nh.cx, nh.cy);
            const float radius = std::max(nh.radius_x, nh.radius_y) * view.pt_to_ui * 1.45f;
            view.draw_list->AddCircleFilled(center, radius, accent_alpha(pal, 0.28f), 20);
            view.draw_list->AddCircle(center, radius, to_u32(pal.accent), 20, 1.8f);
        }
    }

    const ImVec2 top = view.to_screen(ph_x, ph_y0);
    const ImVec2 bottom = view.to_screen(ph_x, ph_y1);
    view.draw_list->AddLine(top, bottom, to_u32(pal.accent), 2.4f);
    view.draw_list->AddCircleFilled(top, 4.5f, to_u32(pal.accent));

    if (playing)
    {
        follow_playhead(ed, top.y, bottom.y, user_scrolled);
    }
}

// Pitch dragging starts only after a small movement and is relative to the grab point, so
// clicking a note (even off-centre) never changes it.
void update_note_drag(EditorState& ed, const SheetLayout& layout, size_t page_idx, float my_pt)
{
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        ed.dragging_note = false;
        ed.drag_snapshot_taken = false;
        return;
    }
    if (!ImGui::IsMouseDragging(ImGuiMouseButton_Left, 4.0f))
    {
        return;
    }
    for (const auto& mh : layout.measures)
    {
        if (mh.page_idx != page_idx || mh.staff_idx != ed.sel.staff_idx || mh.measure_idx != ed.sel.measure_idx)
        {
            continue;
        }
        const int steps = static_cast<int>(std::lround((ed.drag_start_y_pt - my_pt) / (0.5f * mh.sp)));
        const int staff_pos = std::clamp(ed.drag_start_staff_pos + steps, -10, 18);
        if (staff_pos != ed.drag_last_staff_pos)
        {
            ed.set_selected_staff_pos(staff_pos, !ed.drag_snapshot_taken);
            ed.drag_snapshot_taken = true;
            ed.drag_last_staff_pos = staff_pos;
        }
        if (const auto* sel_note = ed.selected_note())
        {
            ImGui::SetTooltip("%s", sel_note->pitch.to_string().c_str());
        }
        return;
    }
}

// Translucent notehead (with ledger lines) where a click would insert a note.
void draw_ghost_note(const EditorState& ed, const PageHover& hover, const PageView& view, const UiPalette& pal,
                     float mx_pt, float my_pt)
{
    const MeasureHit& mh = *hover.measure;
    const int staff_pos = staff_pos_at(mh, my_pt);
    const float gy_pt = mh.y_bottom - static_cast<float>(staff_pos) * (0.5f * mh.sp);
    const float gx_pt = (ed.tool == EditTool::InsertChord && hover.event) ? hover.event->x_center : mx_pt;
    const ImVec2 ghost_pos = view.to_screen(gx_pt, gy_pt);
    const ImU32 ghost_col = accent_alpha(pal, 0.55f);
    const float sp_px = mh.sp * view.pt_to_ui;
    view.draw_list->AddEllipseFilled(ghost_pos, ImVec2(sp_px * 0.65f, sp_px * 0.45f), ghost_col, -0.35f);

    auto ledger = [&](int p)
    {
        const float ly = view.origin.y + (mh.y_bottom - p * 0.5f * mh.sp) * view.pt_to_ui;
        view.draw_list->AddLine(ImVec2(ghost_pos.x - sp_px, ly), ImVec2(ghost_pos.x + sp_px, ly), ghost_col, 1.4f);
    };
    for (int p = -2; p >= staff_pos; p -= 2)
    {
        ledger(p);
    }
    for (int p = 10; p <= staff_pos; p += 2)
    {
        ledger(p);
    }
    const Pitch ghost_pitch = Score::staff_pos_to_pitch(staff_pos, mh.clef, mh.key);
    ImGui::SetTooltip("%s (%s)", ghost_pitch.to_string().c_str(),
                      ed.tool == EditTool::InsertChord ? "Add to chord" : "Click to add");
}

// Selects the clicked note (Ctrl toggles it in the multi-selection) and arms pitch dragging.
void click_event(EditorState& ed, Synthesizer& synth, const PageHover& hover, float my_pt)
{
    const EventHit& eh = *hover.event;
    if (ImGui::GetIO().KeyCtrl)
    {
        ed.toggle_multi_selection(eh.staff_idx, eh.measure_idx, eh.event_idx);
        return;
    }
    const bool in_multi = ed.has_multi_selection() && ed.is_event_selected(eh.staff_idx, eh.measure_idx, eh.event_idx);
    if (!in_multi)
    {
        ed.clear_multi_selection();
    }
    select_hit(ed, eh, hover.note_idx);
    if (auto* sel_note = ed.selected_note(); sel_note && !in_multi)
    {
        ed.preview_pitch(sel_note->pitch, ed.sel.staff_idx);
        ed.dragging_note = true;
        ed.drag_snapshot_taken = false;
        ed.drag_start_staff_pos =
            Score::pitch_to_staff_pos(sel_note->pitch, ed.score.effective_clef(ed.sel.staff_idx, ed.sel.measure_idx));
        ed.drag_last_staff_pos = ed.drag_start_staff_pos;
        ed.drag_start_y_pt = my_pt;
    }
    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
    {
        set_playback_position(ed, synth, eh.beat_start);
    }
}

// Inserts a note/rest (or stacks a chord note) at the clicked staff position.
void insert_at_click(EditorState& ed, const SheetLayout& layout, const PageHover& hover, float mx_pt, float my_pt)
{
    const MeasureHit& mh = *hover.measure;
    const Pitch pitch = Score::staff_pos_to_pitch(staff_pos_at(mh, my_pt), mh.clef, mh.key);
    if (ed.tool == EditTool::InsertChord && hover.event && hover.event->measure_idx == mh.measure_idx &&
        hover.event->staff_idx == mh.staff_idx)
    {
        ed.insert_event_at(mh.staff_idx, mh.measure_idx, hover.event->event_idx, pitch, false, /*stack_chord=*/true);
        return;
    }
    size_t insert_idx = 0;
    for (const auto& eh : layout.events)
    {
        if (eh.staff_idx == mh.staff_idx && eh.measure_idx == mh.measure_idx && eh.x_center < mx_pt)
        {
            insert_idx = eh.event_idx + 1;
        }
    }
    ed.insert_event_at(mh.staff_idx, mh.measure_idx, insert_idx, pitch, ed.tool == EditTool::InsertRest,
                       /*stack_chord=*/false);
}

// Hover feedback and mouse buttons on a hovered page. Returns true when the context menu should open.
bool handle_page_mouse(EditorState& ed, Synthesizer& synth, const SheetLayout& layout, const PageView& view,
                       const PageHover& hover, const UiPalette& pal, float mx_pt, float my_pt)
{
    const ImGuiIO& io = ImGui::GetIO();
    const bool insert_mode = ed.tool == EditTool::InsertNote || ed.tool == EditTool::InsertChord ||
                             ed.tool == EditTool::InsertRest || io.KeyShift;

    if (hover.measure && insert_mode && ed.tool != EditTool::InsertRest)
    {
        draw_ghost_note(ed, hover, view, pal, mx_pt, my_pt);
    }
    else if (hover.event)
    {
        view.draw_list->AddRect(view.to_screen(hover.event->x0, hover.event->y0),
                                view.to_screen(hover.event->x1, hover.event->y1), accent_alpha(pal, 0.45f), 4.0f);
    }

    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        if (!insert_mode && hover.event)
        {
            click_event(ed, synth, hover, my_pt);
        }
        else if (hover.measure && (insert_mode || ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)))
        {
            insert_at_click(ed, layout, hover, mx_pt, my_pt);
        }
        else if (!insert_mode)
        {
            // Empty space: start a rubber band (see update_rect_selection).
            ed.rect_selecting = true;
            ed.rect_page = view.page_idx;
            ed.rect_x0_pt = mx_pt;
            ed.rect_y0_pt = my_pt;
        }
    }

    // Middle click (dragging pans instead): select and set the playback position, never modify.
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Middle) &&
        io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Middle] < kClickSlopSqrPx)
    {
        if (hover.event)
        {
            ed.clear_multi_selection();
            select_hit(ed, *hover.event, hover.note_idx);
            set_playback_position(ed, synth, hover.event->beat_start);
        }
        else if (hover.measure)
        {
            set_playback_position(ed, synth, hover.measure->beat_start);
        }
    }

    if (!ImGui::IsMouseClicked(ImGuiMouseButton_Right))
    {
        return false;
    }
    if (hover.event)
    {
        select_hit(ed, *hover.event, hover.note_idx);
    }
    else if (hover.measure)
    {
        ed.sel = {true, hover.measure->staff_idx, hover.measure->measure_idx, 0, 0};
        ed.clamp_selection();
    }
    return true;
}

} // namespace

void draw_sheet_viewport(EditorState& ed, Synthesizer& synth, const SheetLayout& layout, const PageTextureCache& cache,
                         const UiPalette& pal)
{
    const ImGuiIO& io = ImGui::GetIO();
    bool open_context_menu = false;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, pal.canvas_bg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("Sheet", nullptr, ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::PopStyleVar();

    const bool sheet_hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
    if (sheet_hovered && io.KeyCtrl && std::abs(io.MouseWheel) > 0.01f)
    {
        ed.zoom =
            std::clamp(ed.zoom * (io.MouseWheel > 0.0f ? 1.12f : 0.89f), EditorState::kMinZoom, EditorState::kMaxZoom);
    }
    if (sheet_hovered && ImGui::IsMouseDragging(ImGuiMouseButton_Middle))
    {
        ImGui::SetScrollX(ImGui::GetScrollX() - io.MouseDelta.x);
        ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
    }

    // Any scrolling (wheel, scrollbar, dragging) that did not come from following the playhead.
    const bool user_scrolled = std::abs(ImGui::GetScrollY() - ed.follow_scroll_y) > 1.5f;
    ed.follow_scroll_y = ImGui::GetScrollY();

    const float canvas_w = ImGui::GetContentRegionAvail().x;
    constexpr float kSideMargin = 24.0f;
    constexpr float kPageGap = 28.0f;
    constexpr float kTopPad = 24.0f;

    const auto& page_textures = cache.pages();
    if (ed.request_fit_width)
    {
        ed.request_fit_width = false;
        float max_pt_w = 0.0f;
        for (const auto& ptex : page_textures)
        {
            max_pt_w = std::max(max_pt_w, ptex.pt_w);
        }
        if (max_pt_w > 0.0f)
        {
            const float avail_w = std::max(100.0f, canvas_w - 2.0f * kSideMargin);
            ed.zoom = std::clamp(avail_w / max_pt_w, EditorState::kMinZoom, EditorState::kMaxZoom);
        }
    }

    size_t ph_page = 0;
    float ph_x = 0.0f;
    float ph_y0 = 0.0f;
    float ph_y1 = 0.0f;
    const double cur_beat = synth.current_beat();
    const bool show_playhead =
        (synth.is_playing() || cur_beat > 1e-4) && layout.playhead_at_beat(cur_beat, ph_page, ph_x, ph_y0, ph_y1);
    const ImVec2 mouse = ImGui::GetMousePos();

    ImGui::Dummy(ImVec2(1.0f, kTopPad));

    ed.sheet_page_origins.clear();
    for (size_t page_idx = 0; page_idx < page_textures.size(); ++page_idx)
    {
        const auto& ptex = page_textures[page_idx];
        const ImVec2 size(ptex.pt_w * ed.zoom, ptex.pt_h * ed.zoom);
        ImGui::SetCursorPosX(std::max(kSideMargin, (canvas_w - size.x) * 0.5f));
        const PageView view{page_idx, ImGui::GetCursorScreenPos(), ed.zoom, ImGui::GetWindowDrawList()};
        ed.sheet_page_origins.push_back(view.origin);

        const bool page_hovered = draw_page(view, ptex, size, pal);
        const float mx_pt = (mouse.x - view.origin.x) / view.pt_to_ui;
        const float my_pt = (mouse.y - view.origin.y) / view.pt_to_ui;

        draw_selection_overlays(ed, layout, view, pal);
        update_rect_selection(ed, synth, layout, view, pal);
        if (show_playhead && ph_page == page_idx)
        {
            draw_playback_overlay(ed, layout, view, pal, cur_beat, ph_x, ph_y0, ph_y1, synth.is_playing(),
                                  user_scrolled);
        }

        if (ed.dragging_note)
        {
            update_note_drag(ed, layout, page_idx, my_pt);
        }
        else if (page_hovered)
        {
            const PageHover hover = find_hover(layout, page_idx, mx_pt, my_pt);
            open_context_menu |= handle_page_mouse(ed, synth, layout, view, hover, pal, mx_pt, my_pt);
        }

        ImGui::Dummy(ImVec2(1.0f, kPageGap));
    }

    // Extra bottom clearance so the floating transport bar never covers the end of the last page
    ImGui::Dummy(ImVec2(1.0f, 64.0f));

    if (open_context_menu)
    {
        ImGui::OpenPopup("##SheetContext");
    }
    draw_context_menu(ed);

    const ImVec2 win_pos = ImGui::GetWindowPos();
    const ImVec2 win_size = ImGui::GetWindowSize();
    ImGui::End();
    ImGui::PopStyleColor();

    draw_transport_bar(ed, synth, layout, pal, win_pos, win_size, cur_beat);
}

} // namespace takt::ui
