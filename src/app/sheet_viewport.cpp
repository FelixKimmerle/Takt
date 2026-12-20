#include "sheet_viewport.hpp"

#include "export.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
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
        ImGui::Separator();
        if (ImGui::MenuItem("Toggle Tie (~)"))
        {
            ed.toggle_selected_tie();
        }
        if (ImGui::MenuItem("Toggle Slur"))
        {
            ed.toggle_selected_slur();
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
    if (io.WantTextInput)
    {
        return;
    }

    const bool ctrl = io.KeyCtrl;
    const bool shift = io.KeyShift;

    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Z, false))
    {
        if (shift)
        {
            if (ed.redo())
            {
                ed.set_status("Redo", now_sec, 1.5);
            }
        }
        else if (ed.undo())
        {
            ed.set_status("Undo", now_sec, 1.5);
        }
    }
    else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Y, false))
    {
        if (ed.redo())
        {
            ed.set_status("Redo", now_sec, 1.5);
        }
    }
    else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_S, false))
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
    else if (ImGui::IsKeyPressed(ImGuiKey_Space, false))
    {
        if (synth.is_playing())
        {
            synth.pause();
        }
        else
        {
            synth.play();
        }
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
    {
        ed.navigate_event(-1);
    }
    else if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
    {
        ed.navigate_event(+1);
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
        ed.toggle_selected_tie();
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
        ed.zoom = std::clamp(ed.zoom * (io.MouseWheel > 0.0f ? 1.12f : 0.89f), 0.5f, 3.0f);
    }
    if (sheet_hovered && ImGui::IsMouseDragging(ImGuiMouseButton_Middle))
    {
        ImGui::SetScrollX(ImGui::GetScrollX() - io.MouseDelta.x);
        ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
    }

    const float pt_to_ui = ed.zoom;
    const float canvas_w = ImGui::GetContentRegionAvail().x;
    const float page_gap = 28.0f;
    const float top_pad = 24.0f;

    size_t ph_page = 0;
    float ph_x = 0.0f;
    float ph_y0 = 0.0f;
    float ph_y1 = 0.0f;
    const double cur_beat = synth.current_beat();
    const bool show_playhead =
        (synth.is_playing() || cur_beat > 1e-4) && layout.playhead_at_beat(cur_beat, ph_page, ph_x, ph_y0, ph_y1);

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 mouse = ImGui::GetMousePos();

    ImGui::Dummy(ImVec2(1.0f, top_pad));

    const auto& page_textures = cache.pages();
    for (size_t page_idx = 0; page_idx < page_textures.size(); ++page_idx)
    {
        const auto& ptex = page_textures[page_idx];
        const float disp_w = ptex.pt_w * pt_to_ui;
        const float disp_h = ptex.pt_h * pt_to_ui;
        const float x_pad = std::max(24.0f, (canvas_w - disp_w) * 0.5f);

        ImGui::SetCursorPosX(x_pad);
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const ImVec2 p1(p0.x + disp_w, p0.y + disp_h);

        // Soft paper elevation shadow
        const ImU32 sh_outer = ImGui::ColorConvertFloat4ToU32(
            ImVec4(pal.page_shadow.x, pal.page_shadow.y, pal.page_shadow.z, pal.page_shadow.w * 0.45f));
        const ImU32 sh_inner = ImGui::ColorConvertFloat4ToU32(pal.page_shadow);
        draw_list->AddRectFilled(ImVec2(p0.x - 2, p0.y + 4), ImVec2(p1.x + 2, p1.y + 10), sh_outer, 7.0f);
        draw_list->AddRectFilled(ImVec2(p0.x, p0.y + 2), ImVec2(p1.x, p1.y + 5), sh_inner, 5.0f);

        if (ptex.tex)
        {
            ImGui::Image(reinterpret_cast<ImTextureID>(ptex.tex), ImVec2(disp_w, disp_h));
        }
        else
        {
            ImGui::Dummy(ImVec2(disp_w, disp_h));
        }
        draw_list->AddRect(p0, p1, ImGui::ColorConvertFloat4ToU32(pal.border), 3.0f);

        const bool page_hovered = ImGui::IsItemHovered();
        const float mx_pt = (mouse.x - p0.x) / pt_to_ui;
        const float my_pt = (mouse.y - p0.y) / pt_to_ui;

        // Selection highlight overlay
        if (ed.sel.valid)
        {
            for (const auto& eh : layout.events)
            {
                if (eh.page_idx == page_idx && eh.staff_idx == ed.sel.staff_idx &&
                    eh.measure_idx == ed.sel.measure_idx && eh.event_idx == ed.sel.event_idx)
                {
                    const ImVec2 r0(p0.x + (eh.x0 - 2.0f) * pt_to_ui, p0.y + (eh.y0 - 2.0f) * pt_to_ui);
                    const ImVec2 r1(p0.x + (eh.x1 + 2.0f) * pt_to_ui, p0.y + (eh.y1 + 2.0f) * pt_to_ui);
                    draw_list->AddRectFilled(r0, r1, ImGui::ColorConvertFloat4ToU32(pal.accent_soft), 4.0f);
                    draw_list->AddRect(r0, r1, ImGui::ColorConvertFloat4ToU32(pal.accent), 4.0f, 0, 1.5f);
                    if (ed.sel.note_idx < eh.notes.size())
                    {
                        const auto& nh = eh.notes[ed.sel.note_idx];
                        draw_list->AddCircle(ImVec2(p0.x + nh.cx * pt_to_ui, p0.y + nh.cy * pt_to_ui),
                                             std::max(nh.radius_x, nh.radius_y) * pt_to_ui * 1.25f,
                                             ImGui::ColorConvertFloat4ToU32(pal.accent), 20, 2.0f);
                    }
                    break;
                }
            }
        }

        // Active sounding-note glow + vertical playhead + playback auto-scroll
        if (show_playhead && ph_page == page_idx)
        {
            for (const auto& eh : layout.events)
            {
                if (eh.page_idx == page_idx && !eh.is_rest && cur_beat >= eh.beat_start - 1e-4 &&
                    cur_beat < eh.beat_end - 1e-4)
                {
                    const ImU32 glow_fill =
                        ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.28f));
                    const ImU32 glow_ring = ImGui::ColorConvertFloat4ToU32(pal.accent);
                    for (const auto& nh : eh.notes)
                    {
                        const ImVec2 center(p0.x + nh.cx * pt_to_ui, p0.y + nh.cy * pt_to_ui);
                        const float radius = std::max(nh.radius_x, nh.radius_y) * pt_to_ui * 1.45f;
                        draw_list->AddCircleFilled(center, radius, glow_fill, 20);
                        draw_list->AddCircle(center, radius, glow_ring, 20, 1.8f);
                    }
                }
            }

            const float sx = p0.x + ph_x * pt_to_ui;
            const float sy0 = p0.y + ph_y0 * pt_to_ui;
            const float sy1 = p0.y + ph_y1 * pt_to_ui;
            draw_list->AddLine(ImVec2(sx, sy0), ImVec2(sx, sy1), ImGui::ColorConvertFloat4ToU32(pal.accent), 2.4f);
            draw_list->AddCircleFilled(ImVec2(sx, sy0), 4.5f, ImGui::ColorConvertFloat4ToU32(pal.accent));

            if (synth.is_playing())
            {
                const float win_top = ImGui::GetWindowPos().y + 30.0f;
                const float win_bot = ImGui::GetWindowPos().y + ImGui::GetWindowHeight() - 30.0f;
                if (sy0 < win_top || sy1 > win_bot)
                {
                    const float target_scroll = ImGui::GetScrollY() + (sy0 - win_top) - 40.0f;
                    ImGui::SetScrollY(std::max(0.0f, target_scroll));
                }
            }
        }

        // Direct mouse interaction on this page
        if (page_hovered || ed.dragging_note)
        {
            const MeasureHit* hov_measure = nullptr;
            for (const auto& mh : layout.measures)
            {
                if (mh.page_idx == page_idx && mx_pt >= mh.x0 && mx_pt <= mh.x1 && my_pt >= mh.y_top - 4.0f * mh.sp &&
                    my_pt <= mh.y_bottom + 4.0f * mh.sp)
                {
                    hov_measure = &mh;
                    break;
                }
            }

            const EventHit* hov_event = nullptr;
            size_t hov_note_idx = 0;
            float best_dist = 1e9f;
            for (const auto& eh : layout.events)
            {
                if (eh.page_idx != page_idx || mx_pt < eh.x0 - 4.0f || mx_pt > eh.x1 + 4.0f || my_pt < eh.y0 - 4.0f ||
                    my_pt > eh.y1 + 4.0f)
                {
                    continue;
                }
                if (!eh.notes.empty())
                {
                    for (const auto& nh : eh.notes)
                    {
                        const float dist = std::hypot(mx_pt - nh.cx, my_pt - nh.cy);
                        if (dist < best_dist)
                        {
                            best_dist = dist;
                            hov_event = &eh;
                            hov_note_idx = nh.note_idx;
                        }
                    }
                }
                else
                {
                    const float dist = std::hypot(mx_pt - eh.x_center, my_pt - 0.5f * (eh.y0 + eh.y1));
                    if (dist < best_dist)
                    {
                        best_dist = dist;
                        hov_event = &eh;
                        hov_note_idx = 0;
                    }
                }
            }

            if (ed.dragging_note)
            {
                if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
                {
                    for (const auto& mh : layout.measures)
                    {
                        if (mh.page_idx == page_idx && mh.staff_idx == ed.sel.staff_idx &&
                            mh.measure_idx == ed.sel.measure_idx)
                        {
                            const int staff_pos = std::clamp(
                                static_cast<int>(std::lround((mh.y_bottom - my_pt) / (0.5f * mh.sp))), -10, 18);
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
                            break;
                        }
                    }
                }
                else
                {
                    ed.dragging_note = false;
                    ed.drag_snapshot_taken = false;
                }
            }
            else if (page_hovered)
            {
                const bool insert_mode = (ed.tool == EditTool::InsertNote || ed.tool == EditTool::InsertChord ||
                                          ed.tool == EditTool::InsertRest || io.KeyShift);

                // Ghost notehead preview while inserting notes/chords
                if (hov_measure && insert_mode && ed.tool != EditTool::InsertRest)
                {
                    const int staff_pos = std::clamp(
                        static_cast<int>(std::lround((hov_measure->y_bottom - my_pt) / (0.5f * hov_measure->sp))), -8,
                        16);
                    const float gy_pt =
                        hov_measure->y_bottom - static_cast<float>(staff_pos) * (0.5f * hov_measure->sp);
                    const float gx_pt = (ed.tool == EditTool::InsertChord && hov_event) ? hov_event->x_center : mx_pt;
                    const ImVec2 ghost_pos(p0.x + gx_pt * pt_to_ui, p0.y + gy_pt * pt_to_ui);
                    const ImU32 ghost_col =
                        ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.55f));
                    draw_list->AddEllipseFilled(
                        ghost_pos, ImVec2(hov_measure->sp * 0.65f * pt_to_ui, hov_measure->sp * 0.45f * pt_to_ui),
                        ghost_col, -0.35f);

                    for (int p = -2; p >= staff_pos; p -= 2)
                    {
                        const float ly = p0.y + (hov_measure->y_bottom - p * 0.5f * hov_measure->sp) * pt_to_ui;
                        draw_list->AddLine(ImVec2(ghost_pos.x - hov_measure->sp * pt_to_ui, ly),
                                           ImVec2(ghost_pos.x + hov_measure->sp * pt_to_ui, ly), ghost_col, 1.4f);
                    }
                    for (int p = 10; p <= staff_pos; p += 2)
                    {
                        const float ly = p0.y + (hov_measure->y_bottom - p * 0.5f * hov_measure->sp) * pt_to_ui;
                        draw_list->AddLine(ImVec2(ghost_pos.x - hov_measure->sp * pt_to_ui, ly),
                                           ImVec2(ghost_pos.x + hov_measure->sp * pt_to_ui, ly), ghost_col, 1.4f);
                    }
                    const Pitch ghost_pitch = Score::staff_pos_to_pitch(staff_pos, hov_measure->clef, hov_measure->key);
                    ImGui::SetTooltip("%s (%s)", ghost_pitch.to_string().c_str(),
                                      ed.tool == EditTool::InsertChord ? "Add to chord" : "Click to add");
                }
                else if (hov_event)
                {
                    const ImVec2 r0(p0.x + hov_event->x0 * pt_to_ui, p0.y + hov_event->y0 * pt_to_ui);
                    const ImVec2 r1(p0.x + hov_event->x1 * pt_to_ui, p0.y + hov_event->y1 * pt_to_ui);
                    draw_list->AddRect(
                        r0, r1, ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.45f)),
                        4.0f);
                }

                if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                {
                    if (!insert_mode && hov_event)
                    {
                        ed.sel = {true, hov_event->staff_idx, hov_event->measure_idx, hov_event->event_idx,
                                  hov_note_idx};
                        if (auto* sel_note = ed.selected_note())
                        {
                            ed.preview_pitch(sel_note->pitch, ed.sel.staff_idx);
                            ed.dragging_note = true;
                            ed.drag_snapshot_taken = false;
                            ed.drag_last_staff_pos = Score::pitch_to_staff_pos(
                                sel_note->pitch, ed.score.effective_clef(ed.sel.staff_idx, ed.sel.measure_idx));
                        }
                        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                        {
                            synth.seek_beat(hov_event->beat_start);
                        }
                    }
                    else if (hov_measure && (insert_mode || ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)))
                    {
                        const int staff_pos = std::clamp(
                            static_cast<int>(std::lround((hov_measure->y_bottom - my_pt) / (0.5f * hov_measure->sp))),
                            -8, 16);
                        const Pitch pitch = Score::staff_pos_to_pitch(staff_pos, hov_measure->clef, hov_measure->key);

                        if (ed.tool == EditTool::InsertChord && hov_event &&
                            hov_event->measure_idx == hov_measure->measure_idx &&
                            hov_event->staff_idx == hov_measure->staff_idx)
                        {
                            ed.insert_event_at(hov_measure->staff_idx, hov_measure->measure_idx, hov_event->event_idx,
                                               pitch, false, /*stack_chord=*/true);
                        }
                        else
                        {
                            size_t insert_idx = 0;
                            for (const auto& eh : layout.events)
                            {
                                if (eh.staff_idx == hov_measure->staff_idx &&
                                    eh.measure_idx == hov_measure->measure_idx && eh.x_center < mx_pt)
                                {
                                    insert_idx = eh.event_idx + 1;
                                }
                            }
                            ed.insert_event_at(hov_measure->staff_idx, hov_measure->measure_idx, insert_idx, pitch,
                                               ed.tool == EditTool::InsertRest, /*stack_chord=*/false);
                        }
                    }
                    else if (hov_measure)
                    {
                        synth.seek_beat(hov_measure->beat_start);
                    }
                }

                if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                {
                    if (hov_event)
                    {
                        ed.sel = {true, hov_event->staff_idx, hov_event->measure_idx, hov_event->event_idx,
                                  hov_note_idx};
                    }
                    else if (hov_measure)
                    {
                        ed.sel = {true, hov_measure->staff_idx, hov_measure->measure_idx, 0, 0};
                        ed.clamp_selection();
                    }
                    open_context_menu = true;
                }
            }
        }

        ImGui::Dummy(ImVec2(1.0f, page_gap));
    }

    // Extra bottom clearance so the floating Liquid Glass capsule never obscures the bottom of the last page
    ImGui::Dummy(ImVec2(1.0f, 64.0f));

    if (open_context_menu)
    {
        ImGui::OpenPopup("##SheetContext");
    }
    draw_context_menu(ed);

    // Floating Liquid Glass transport & zoom pill hovering at bottom-center of the Sheet viewport
    const ImVec2 win_pos = ImGui::GetWindowPos();
    const ImVec2 win_size = ImGui::GetWindowSize();
    const float pill_w = 340.0f;
    const float pill_h = 42.0f;
    const ImVec2 pill_pos(win_pos.x + (win_size.x - pill_w) * 0.5f, win_pos.y + win_size.y - pill_h - 18.0f);

    ImGui::End();
    ImGui::PopStyleColor();

    if (win_size.x > pill_w + 24.0f && win_size.y > 160.0f)
    {
        ImGui::SetNextWindowPos(pill_pos);
        ImGui::SetNextWindowSize(ImVec2(pill_w, pill_h));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 7.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));

        ImGui::Begin("##FloatingGlassBar", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                         ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
                         ImGuiWindowFlags_NoScrollWithMouse);

        ImDrawList* fdl = ImGui::GetWindowDrawList();
        draw_glass_capsule(fdl, pill_pos, ImVec2(pill_pos.x + pill_w, pill_pos.y + pill_h), pill_h * 0.5f, pal,
                           ed.theme);

        // Vector Play/Pause + Stop
        ImGui::SetCursorPos(ImVec2(10.0f, (pill_h - 28.0f) * 0.5f));
        if (play_pause_button("FloatPlay", synth.is_playing(), pal, 28.0f))
        {
            if (synth.is_playing())
            {
                synth.pause();
            }
            else
            {
                synth.play();
            }
        }
        ImGui::SameLine(0, 6);
        ImGui::SetCursorPosY((pill_h - 26.0f) * 0.5f);
        if (stop_icon_button("FloatStop", pal, 26.0f))
        {
            synth.stop();
        }

        // Beat / Total beats readout
        ImGui::SameLine(0, 12);
        ImGui::SetCursorPosY((pill_h - ImGui::GetTextLineHeight()) * 0.5f);
        char beat_buf[32];
        std::snprintf(beat_buf, sizeof(beat_buf), "Beat %.1f / %.0f", cur_beat + 1.0,
                      std::max(1.0, layout.total_beats));
        ImGui::TextColored(pal.text_muted, "%s", beat_buf);

        // Subtle vertical glass divider
        const float div_x = pill_pos.x + 196.0f;
        fdl->AddLine(ImVec2(div_x, pill_pos.y + 10.0f), ImVec2(div_x, pill_pos.y + pill_h - 10.0f),
                     ImGui::ColorConvertFloat4ToU32(pal.border), 1.0f);

        // Zoom cluster inside floating glass capsule
        ImGui::SetCursorPos(ImVec2(208.0f, (pill_h - 26.0f) * 0.5f));
        if (pill_button("-##FZoomOut", false, pal, ImVec2(26, 26), ed.theme))
        {
            ed.zoom = std::clamp(ed.zoom - 0.15f, 0.5f, 3.0f);
        }
        ImGui::SameLine(0, 4);
        char zoom_lbl[16];
        std::snprintf(zoom_lbl, sizeof(zoom_lbl), "%.0f%%", ed.zoom * 100.0f);
        if (pill_button(zoom_lbl, false, pal, ImVec2(54, 26), ed.theme))
        {
            ed.zoom = 1.25f;
        }
        ImGui::SameLine(0, 4);
        if (pill_button("+##FZoomIn", false, pal, ImVec2(26, 26), ed.theme))
        {
            ed.zoom = std::clamp(ed.zoom + 0.15f, 0.5f, 3.0f);
        }

        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
    }
}

} // namespace takt::ui
