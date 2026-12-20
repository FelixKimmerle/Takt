#include "code_editor.hpp"

#include <imgui_internal.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace takt::ui
{
namespace
{

ImU32 token_color(TokenKind kind, ThemeMode theme)
{
    if (theme == ThemeMode::Light)
    {
        switch (kind)
        {
        case TokenKind::Comment:
            return IM_COL32(126, 134, 148, 255); // muted slate
        case TokenKind::HeaderKey:
            return IM_COL32(138, 43, 180, 255); // purple
        case TokenKind::HeaderValue:
            return IM_COL32(28, 122, 74, 255); // emerald
        case TokenKind::StaffAttr:
            return IM_COL32(22, 110, 178, 255); // blue
        case TokenKind::NotePitch:
            return IM_COL32(24, 30, 42, 255); // deep ink
        case TokenKind::Accidental:
            return IM_COL32(198, 66, 36, 255); // vermilion
        case TokenKind::Duration:
            return IM_COL32(34, 108, 196, 255); // crisp blue
        case TokenKind::Rest:
            return IM_COL32(118, 126, 140, 255); // muted cool gray
        case TokenKind::ChordBracket:
            return IM_COL32(176, 98, 14, 255); // warm amber
        case TokenKind::Tuplet:
            return IM_COL32(156, 56, 152, 255); // magenta
        case TokenKind::Barline:
            return IM_COL32(150, 158, 172, 255); // subtle divider
        case TokenKind::Directive:
            return IM_COL32(14, 126, 136, 255); // teal
        case TokenKind::Dynamic:
            return IM_COL32(186, 46, 114, 255); // crimson-rose
        case TokenKind::TieSlur:
            return IM_COL32(58, 126, 186, 255); // sky
        case TokenKind::Articulation:
            return IM_COL32(172, 92, 18, 255); // ochre
        case TokenKind::Lyric:
            return IM_COL32(22, 134, 88, 255); // emerald string
        case TokenKind::Error:
            return IM_COL32(214, 42, 52, 255); // error red
        }
    }
    else
    {
        switch (kind)
        {
        case TokenKind::Comment:
            return IM_COL32(118, 126, 144, 255); // muted slate
        case TokenKind::HeaderKey:
            return IM_COL32(198, 142, 240, 255); // lavender
        case TokenKind::HeaderValue:
            return IM_COL32(126, 214, 152, 255); // mint
        case TokenKind::StaffAttr:
            return IM_COL32(110, 186, 246, 255); // bright sky
        case TokenKind::NotePitch:
            return IM_COL32(236, 240, 248, 255); // crisp off-white
        case TokenKind::Accidental:
            return IM_COL32(248, 134, 112, 255); // coral
        case TokenKind::Duration:
            return IM_COL32(114, 182, 252, 255); // luminous blue
        case TokenKind::Rest:
            return IM_COL32(142, 150, 166, 255); // cool gray
        case TokenKind::ChordBracket:
            return IM_COL32(244, 192, 102, 255); // gold
        case TokenKind::Tuplet:
            return IM_COL32(228, 138, 224, 255); // orchid
        case TokenKind::Barline:
            return IM_COL32(110, 118, 134, 255); // subtle divider
        case TokenKind::Directive:
            return IM_COL32(94, 212, 206, 255); // cyan
        case TokenKind::Dynamic:
            return IM_COL32(244, 126, 174, 255); // rose
        case TokenKind::TieSlur:
            return IM_COL32(128, 192, 246, 255); // soft blue
        case TokenKind::Articulation:
            return IM_COL32(242, 178, 96, 255); // amber
        case TokenKind::Lyric:
            return IM_COL32(134, 218, 162, 255); // mint string
        case TokenKind::Error:
            return IM_COL32(248, 96, 104, 255); // error red
        }
    }
    return IM_COL32(220, 220, 220, 255);
}

void compute_cursor_line_col(const std::string& text, int byte_cursor, int& out_line, int& out_col)
{
    out_line = 0;
    out_col = 0;
    const size_t limit = std::min(text.size(), static_cast<size_t>(std::max(0, byte_cursor)));
    for (size_t i = 0; i < limit; ++i)
    {
        if (text[i] == '\n')
        {
            ++out_line;
            out_col = 0;
        }
        else if ((static_cast<unsigned char>(text[i]) & 0xC0u) != 0x80u)
        {
            ++out_col;
        }
    }
}

} // namespace

bool render_takt_code_editor(const char* id, std::string& text, const AnalysisResult& analysis, ImFont* mono_font,
                             ThemeMode theme, const UiPalette& pal, ImVec2 size)
{
    ImGui::PushID(id);
    if (mono_font)
    {
        ImGui::PushFont(mono_font);
    }

    const float line_h = ImGui::GetTextLineHeight();
    const float char_w = ImGui::CalcTextSize("M").x;
    const float gutter_w = 38.0f;
    const ImGuiStyle& style = ImGui::GetStyle();
    const ImVec2 frame_pad = style.FramePadding;

    // Count total lines
    int total_lines = 1;
    for (char c : text)
    {
        if (c == '\n')
        {
            ++total_lines;
        }
    }

    const ImVec2 outer_pos = ImGui::GetCursorScreenPos();
    const float total_w = std::max(140.0f, size.x);
    const float total_h = std::max(120.0f, size.y);
    const float editor_w = std::max(80.0f, total_w - gutter_w);

    // Reserve outer area: draw gutter on left, InputTextMultiline on right
    ImDrawList* parent_dl = ImGui::GetWindowDrawList();
    const ImU32 gutter_bg = ImGui::ColorConvertFloat4ToU32(pal.surface_bg);
    const ImU32 border_col = ImGui::ColorConvertFloat4ToU32(pal.border);
    const ImU32 num_col = ImGui::ColorConvertFloat4ToU32(pal.text_muted);

    // Position the InputTextMultiline right next to the line-number gutter
    ImGui::SetCursorScreenPos(ImVec2(outer_pos.x + gutter_w, outer_pos.y));

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 0.0f)); // hide raw monochrome glyphs
    ImGui::PushStyleColor(ImGuiCol_FrameBg, pal.surface_alt);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);

    const bool changed =
        ImGui::InputTextMultiline("##Input", &text, ImVec2(editor_w, total_h), ImGuiInputTextFlags_AllowTabInput);

    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);

    const ImGuiID input_id = ImGui::GetItemID();
    const bool active = ImGui::IsItemActive();
    const bool hovered = ImGui::IsItemHovered();

    // Locate the internal scrolling child window created by InputTextMultiline
    ImGuiContext* g = ImGui::GetCurrentContext();
    ImGuiWindow* child_win = nullptr;
    if (g)
    {
        for (int i = g->Windows.Size - 1; i >= 0; --i)
        {
            ImGuiWindow* w = g->Windows[i];
            if (w && w->ParentWindow == ImGui::GetCurrentWindow() && w->ID != 0 &&
                std::abs(w->Pos.x - (outer_pos.x + gutter_w)) < 2.0f && std::abs(w->Pos.y - outer_pos.y) < 2.0f)
            {
                child_win = w;
                break;
            }
        }
    }

    const float scroll_x = child_win ? child_win->Scroll.x : 0.0f;
    const float scroll_y = child_win ? child_win->Scroll.y : 0.0f;
    const ImVec2 text_origin(outer_pos.x + gutter_w + frame_pad.x - scroll_x, outer_pos.y + frame_pad.y - scroll_y);
    const ImVec2 clip_min(outer_pos.x + gutter_w + 1.0f, outer_pos.y + 1.0f);
    const ImVec2 clip_max(outer_pos.x + total_w - (child_win && child_win->ScrollbarY ? style.ScrollbarSize : 1.0f),
                          outer_pos.y + total_h - (child_win && child_win->ScrollbarX ? style.ScrollbarSize : 1.0f));

    // Draw line-number gutter
    parent_dl->PushClipRect(outer_pos, ImVec2(outer_pos.x + gutter_w, outer_pos.y + total_h), true);
    parent_dl->AddRectFilled(outer_pos, ImVec2(outer_pos.x + gutter_w, outer_pos.y + total_h), gutter_bg, 4.0f,
                             ImDrawFlags_RoundCornersLeft);
    parent_dl->AddLine(ImVec2(outer_pos.x + gutter_w - 1.0f, outer_pos.y),
                       ImVec2(outer_pos.x + gutter_w - 1.0f, outer_pos.y + total_h), border_col);

    const int first_vis_line = std::max(0, static_cast<int>(std::floor(scroll_y / line_h)) - 1);
    const int last_vis_line = std::min(total_lines - 1, static_cast<int>(std::ceil((scroll_y + total_h) / line_h)) + 1);
    for (int ln = first_vis_line; ln <= last_vis_line; ++ln)
    {
        char nbuf[16];
        std::snprintf(nbuf, sizeof(nbuf), "%3d", ln + 1);
        const float y = text_origin.y + static_cast<float>(ln) * line_h;
        parent_dl->AddText(ImVec2(outer_pos.x + 6.0f, y), num_col, nbuf);
    }
    parent_dl->PopClipRect();

    // Draw syntax-highlighted tokens, diagnostic underlines, and active caret over the text area
    parent_dl->PushClipRect(clip_min, clip_max, true);

    // Subtle current-line highlight when focused
    ImGuiInputTextState* state = ImGui::GetInputTextState(input_id);
    if (active && state)
    {
        int cur_l = 0, cur_c = 0;
        compute_cursor_line_col(text, state->GetCursorPos(), cur_l, cur_c);
        const float cy = text_origin.y + static_cast<float>(cur_l) * line_h;
        const ImU32 line_hl = ImGui::ColorConvertFloat4ToU32(
            ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, theme == ThemeMode::Light ? 0.07f : 0.11f));
        parent_dl->AddRectFilled(ImVec2(clip_min.x, cy), ImVec2(clip_max.x, cy + line_h), line_hl);
    }

    // Draw tokens (only visible lines)
    for (const auto& tok : analysis.tokens)
    {
        if (tok.line < first_vis_line || tok.line > last_vis_line)
        {
            continue;
        }
        if (tok.offset + tok.length > text.size())
        {
            continue;
        }
        const float tx = text_origin.x + static_cast<float>(tok.col) * char_w;
        const float ty = text_origin.y + static_cast<float>(tok.line) * line_h;
        const char* ptr = text.data() + tok.offset;
        parent_dl->AddText(ImVec2(tx, ty), token_color(tok.kind, theme), ptr, ptr + tok.length);
    }

    // Draw diagnostic underlines (red for errors, amber for measure beat warnings)
    for (const auto& d : analysis.diagnostics)
    {
        if (d.line < first_vis_line || d.line > last_vis_line)
        {
            continue;
        }
        const float ux0 = text_origin.x + static_cast<float>(d.col) * char_w;
        const float ux1 = text_origin.x + static_cast<float>(std::max(d.end_col, d.col + 1)) * char_w;
        const float uy = text_origin.y + static_cast<float>(d.line + 1) * line_h - 1.5f;
        const ImU32 ucol = (d.severity == DiagnosticSeverity::Error) ? ImGui::ColorConvertFloat4ToU32(pal.danger)
                                                                     : IM_COL32(226, 162, 34, 255);
        parent_dl->AddLine(ImVec2(ux0, uy), ImVec2(ux1, uy), ucol, 1.8f);
    }

    // Draw crisp blinking text caret when focused
    if (active && state)
    {
        const bool blink_on = std::fmod(state->CursorAnim, 1.1f) < 0.65f;
        if (blink_on)
        {
            int cur_l = 0, cur_c = 0;
            compute_cursor_line_col(text, state->GetCursorPos(), cur_l, cur_c);
            const float cx = text_origin.x + static_cast<float>(cur_c) * char_w;
            const float cy = text_origin.y + static_cast<float>(cur_l) * line_h;
            parent_dl->AddLine(ImVec2(cx, cy + 1.0f), ImVec2(cx, cy + line_h - 1.0f),
                               ImGui::ColorConvertFloat4ToU32(pal.accent), 1.8f);
        }
    }

    parent_dl->PopClipRect();

    // Hover tooltip on diagnostics or musical tokens (pitch/MIDI/Hz)
    if (hovered)
    {
        const ImVec2 m = ImGui::GetMousePos();
        if (m.x >= clip_min.x && m.x <= clip_max.x && m.y >= clip_min.y && m.y <= clip_max.y)
        {
            const int hline = static_cast<int>(std::floor((m.y - text_origin.y) / line_h));
            const int hcol = static_cast<int>(std::floor((m.x - text_origin.x) / char_w));
            bool showed = false;
            for (const auto& d : analysis.diagnostics)
            {
                if (d.line == hline && hcol >= d.col && hcol <= std::max(d.end_col, d.col + 2))
                {
                    ImGui::SetTooltip("%s: %s", d.severity == DiagnosticSeverity::Error ? "Error" : "Warning",
                                      d.message.c_str());
                    showed = true;
                    break;
                }
            }
            if (!showed)
            {
                if (const Token* tok = analysis.token_at(hline, hcol); tok && !tok->hover_md.empty())
                {
                    // Strip markdown bold/backticks cleanly for compact tooltip
                    std::string plain;
                    plain.reserve(tok->hover_md.size());
                    for (char c : tok->hover_md)
                    {
                        if (c != '*' && c != '`')
                        {
                            plain.push_back(c);
                        }
                    }
                    ImGui::SetTooltip("%s", plain.c_str());
                }
            }
        }
    }

    // Advance layout cursor cleanly below the combined gutter+editor box
    ImGui::SetCursorScreenPos(ImVec2(outer_pos.x, outer_pos.y + total_h));
    ImGui::Dummy(ImVec2(total_w, 0.0f));

    if (mono_font)
    {
        ImGui::PopFont();
    }
    ImGui::PopID();
    return changed;
}

} // namespace takt::ui
