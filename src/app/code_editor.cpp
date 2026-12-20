#include "code_editor.hpp"

#include <imgui_internal.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace takt::ui
{
// Every color keeps at least WCAG AA text contrast (4.5:1) against the editor background
// (UiPalette::surface_alt); the GUI test syntax_contrast checks it.
ImU32 token_color(TokenKind kind, ThemeMode theme)
{
    if (theme == ThemeMode::Light)
    {
        switch (kind)
        {
        case TokenKind::Comment:
            return IM_COL32(100, 106, 117, 255); // muted slate
        case TokenKind::HeaderKey:
            return IM_COL32(138, 43, 180, 255); // purple
        case TokenKind::HeaderValue:
            return IM_COL32(27, 120, 73, 255); // emerald
        case TokenKind::StaffAttr:
            return IM_COL32(22, 109, 176, 255); // blue
        case TokenKind::NotePitch:
            return IM_COL32(24, 30, 42, 255); // deep ink
        case TokenKind::Accidental:
            return IM_COL32(186, 62, 34, 255); // vermilion
        case TokenKind::Duration:
            return IM_COL32(33, 105, 190, 255); // crisp blue
        case TokenKind::Rest:
            return IM_COL32(88, 94, 105, 255); // muted cool gray
        case TokenKind::ChordBracket:
            return IM_COL32(158, 88, 13, 255); // warm amber
        case TokenKind::Tuplet:
            return IM_COL32(156, 56, 152, 255); // magenta
        case TokenKind::Barline:
            return IM_COL32(100, 106, 115, 255); // subtle divider
        case TokenKind::Directive:
            return IM_COL32(13, 116, 125, 255); // teal
        case TokenKind::Dynamic:
            return IM_COL32(186, 46, 114, 255); // crimson-rose
        case TokenKind::TieSlur:
            return IM_COL32(50, 108, 160, 255); // sky
        case TokenKind::Articulation:
            return IM_COL32(160, 86, 17, 255); // ochre
        case TokenKind::Lyric:
            return IM_COL32(20, 119, 78, 255); // emerald string
        case TokenKind::Error:
            return IM_COL32(201, 39, 49, 255); // error red
        }
    }
    else
    {
        switch (kind)
        {
        case TokenKind::Comment:
            return IM_COL32(152, 158, 172, 255); // muted slate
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
            return IM_COL32(167, 173, 185, 255); // cool gray
        case TokenKind::ChordBracket:
            return IM_COL32(244, 192, 102, 255); // gold
        case TokenKind::Tuplet:
            return IM_COL32(228, 138, 224, 255); // orchid
        case TokenKind::Barline:
            return IM_COL32(152, 158, 169, 255); // subtle divider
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
            return IM_COL32(249, 117, 124, 255); // error red
        }
    }
    return IM_COL32(220, 220, 220, 255);
}

namespace
{

// Visual row layout of the editor text. Without soft wrap there is one row per line; with soft
// wrap the rows come from the same ImGui word-wrap routine InputTextMultiline uses internally
// (ImGuiInputTextFlags_WordWrap), so the colored overlay lines up with the hidden text exactly.
struct TextLayout
{
    std::vector<int> row_starts;  // byte offset where each visual row begins
    std::vector<int> row_line;    // logical (0-based) line of each visual row
    std::vector<int> line_starts; // byte offset where each logical line begins

    int row_of_offset(int offset) const
    {
        const auto it = std::upper_bound(row_starts.begin(), row_starts.end(), offset);
        return std::max(0, static_cast<int>(it - row_starts.begin()) - 1);
    }

    int offset_of_line_col(int line, int col) const
    {
        if (line_starts.empty())
        {
            return 0;
        }
        const int clamped = std::clamp(line, 0, static_cast<int>(line_starts.size()) - 1);
        return line_starts[static_cast<size_t>(clamped)] + std::max(0, col);
    }

    void line_col_of_offset(int offset, int& line, int& col) const
    {
        const auto it = std::upper_bound(line_starts.begin(), line_starts.end(), offset);
        line = std::max(0, static_cast<int>(it - line_starts.begin()) - 1);
        col = offset - line_starts[static_cast<size_t>(line)];
    }
};

TextLayout build_text_layout(const std::string& text, bool soft_wrap, float wrap_width)
{
    TextLayout layout;
    layout.line_starts.push_back(0);
    for (size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] == '\n')
        {
            layout.line_starts.push_back(static_cast<int>(i + 1));
        }
    }

    const char* const begin = text.data();
    const char* const end = begin + text.size();
    int line = 0;
    for (const char* s = begin; s < end;)
    {
        layout.row_starts.push_back(static_cast<int>(s - begin));
        layout.row_line.push_back(line);
        const char* eol = soft_wrap ? ImFontCalcWordWrapPositionEx(ImGui::GetFont(), ImGui::GetFontSize(), s, end,
                                                                   wrap_width, ImDrawTextFlags_WrapKeepBlanks)
                                    : static_cast<const char*>(std::memchr(s, '\n', static_cast<size_t>(end - s)));
        if (!eol)
        {
            break;
        }
        s = eol;
        if (s < end && *s == '\n')
        {
            ++s;
            ++line;
        }
    }
    // An empty buffer or a trailing newline still shows one (empty) last row.
    if (text.empty() || text.back() == '\n')
    {
        layout.row_starts.push_back(static_cast<int>(text.size()));
        layout.row_line.push_back(line);
    }
    return layout;
}

// Maps byte offsets of the editor text to screen positions via the visual row layout.
struct TextOverlay
{
    const TextLayout& layout;
    const std::string& text;
    ImVec2 origin; // screen position of the first row's first glyph (scroll applied)
    float line_h = 0.0f;

    int total_rows() const
    {
        return static_cast<int>(layout.row_starts.size());
    }

    int row_start(int row) const
    {
        return layout.row_starts[static_cast<size_t>(row)];
    }

    // End offset of a visual row, excluding its newline.
    int row_end(int row) const
    {
        int end = (row + 1 < total_rows()) ? row_start(row + 1) : static_cast<int>(text.size());
        if (end > row_start(row) && text[static_cast<size_t>(end - 1)] == '\n')
        {
            --end;
        }
        return end;
    }

    float row_y(int row) const
    {
        return origin.y + static_cast<float>(row) * line_h;
    }

    // Screen position of a byte offset (top-left of the glyph cell).
    ImVec2 offset_pos(int offset) const
    {
        const int row = layout.row_of_offset(offset);
        const int start = row_start(row);
        const float x = ImGui::CalcTextSize(text.data() + start, text.data() + std::max(start, offset)).x;
        return ImVec2(origin.x + x, row_y(row));
    }

    // Calls fn(piece_pos, piece_begin, piece_end) for each visual-row piece of [begin, end).
    template <typename Fn> void for_each_row_piece(int begin, int end, Fn&& fn) const
    {
        for (int row = layout.row_of_offset(begin); begin < end && row < total_rows(); ++row)
        {
            begin = std::max(begin, row_start(row));
            const int piece_end = std::min(end, row_end(row));
            if (piece_end > begin)
            {
                fn(offset_pos(begin), begin, piece_end);
            }
        }
    }

    // Byte offset of the glyph under a screen position, or -1.
    int offset_at(ImVec2 pos) const
    {
        const int row = static_cast<int>(std::floor((pos.y - origin.y) / line_h));
        if (row < 0 || row >= total_rows())
        {
            return -1;
        }
        const char* const buf = text.data();
        const int start = row_start(row);
        const int end = row_end(row);
        for (int off = start; off < end;)
        {
            int next = off + 1;
            while (next < end && (static_cast<unsigned char>(buf[next]) & 0xC0u) == 0x80u)
            {
                ++next; // keep UTF-8 sequences together
            }
            if (origin.x + ImGui::CalcTextSize(buf + start, buf + next).x > pos.x)
            {
                return off;
            }
            off = next;
        }
        return -1;
    }
};

// Byte range [begin, end) of a diagnostic, at least one character wide.
std::pair<int, int> diagnostic_range(const Diagnostic& d, const TextLayout& layout, int text_size)
{
    const int begin = std::min(layout.offset_of_line_col(d.line, d.col), text_size);
    const int end = std::min(layout.offset_of_line_col(d.end_line, d.end_col), text_size);
    return {begin, std::max(end, std::min(begin + 1, text_size))};
}

// Line numbers, shown only on the first visual row of each logical line.
void draw_gutter(ImDrawList* dl, const TextOverlay& overlay, ImVec2 pos, ImVec2 size, int first_row, int last_row,
                 const UiPalette& pal)
{
    const ImVec2 end(pos.x + size.x, pos.y + size.y);
    dl->PushClipRect(pos, end, true);
    dl->AddRectFilled(pos, end, ImGui::ColorConvertFloat4ToU32(pal.surface_bg), 4.0f, ImDrawFlags_RoundCornersLeft);
    dl->AddLine(ImVec2(end.x - 1.0f, pos.y), ImVec2(end.x - 1.0f, end.y), ImGui::ColorConvertFloat4ToU32(pal.border));
    const ImU32 num_col = ImGui::ColorConvertFloat4ToU32(pal.text_muted);
    const auto& row_line = overlay.layout.row_line;
    for (int row = first_row; row <= last_row; ++row)
    {
        const int line = row_line[static_cast<size_t>(row)];
        if (row > 0 && row_line[static_cast<size_t>(row - 1)] == line)
        {
            continue; // wrapped continuation row
        }
        char nbuf[16];
        std::snprintf(nbuf, sizeof(nbuf), "%3d", line + 1);
        dl->AddText(ImVec2(pos.x + 6.0f, overlay.row_y(row)), num_col, nbuf);
    }
    dl->PopClipRect();
}

// Colored tokens and diagnostic underlines (red for errors, amber for beat-count warnings) for the
// visible byte range.
void draw_highlighting(ImDrawList* dl, const TextOverlay& overlay, const AnalysisResult& analysis, int vis_begin,
                       int vis_end, ThemeMode theme, const UiPalette& pal)
{
    const char* const buf = overlay.text.data();
    const int text_size = static_cast<int>(overlay.text.size());
    for (const auto& tok : analysis.tokens)
    {
        const int begin = static_cast<int>(tok.offset);
        const int end = begin + static_cast<int>(tok.length);
        if (end > text_size || end < vis_begin || begin > vis_end)
        {
            continue;
        }
        const ImU32 col = token_color(tok.kind, theme);
        overlay.for_each_row_piece(begin, end,
                                   [&](ImVec2 pos, int b, int e)
                                   {
                                       dl->AddText(pos, col, buf + b, buf + e);
                                   });
    }

    for (const auto& d : analysis.diagnostics)
    {
        const auto [begin, end] = diagnostic_range(d, overlay.layout, text_size);
        if (end < vis_begin || begin > vis_end)
        {
            continue;
        }
        const ImU32 ucol = (d.severity == DiagnosticSeverity::Error) ? ImGui::ColorConvertFloat4ToU32(pal.danger)
                                                                     : IM_COL32(226, 162, 34, 255);
        overlay.for_each_row_piece(begin, end,
                                   [&](ImVec2 pos, int b, int e)
                                   {
                                       const float w = std::max(4.0f, ImGui::CalcTextSize(buf + b, buf + e).x);
                                       const float uy = pos.y + overlay.line_h - 1.5f;
                                       dl->AddLine(ImVec2(pos.x, uy), ImVec2(pos.x + w, uy), ucol, 1.8f);
                                   });
    }
}

// Tooltip for the diagnostic or musical token (pitch/MIDI/Hz) under the mouse.
void show_hover_tooltip(const TextOverlay& overlay, const AnalysisResult& analysis)
{
    const int offset = overlay.offset_at(ImGui::GetMousePos());
    if (offset < 0)
    {
        return;
    }
    for (const auto& d : analysis.diagnostics)
    {
        const int begin = overlay.layout.offset_of_line_col(d.line, d.col);
        const int end = std::max(overlay.layout.offset_of_line_col(d.end_line, d.end_col), begin + 2);
        if (offset >= begin && offset < end)
        {
            ImGui::SetTooltip("%s: %s", d.severity == DiagnosticSeverity::Error ? "Error" : "Warning",
                              d.message.c_str());
            return;
        }
    }
    int line = 0;
    int col = 0;
    overlay.layout.line_col_of_offset(offset, line, col);
    if (const Token* tok = analysis.token_at(line, col); tok && !tok->hover_md.empty())
    {
        // Strip markdown bold/backticks for a compact tooltip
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

// The scrolling child window InputTextMultiline creates at `pos` (nullptr if not found).
ImGuiWindow* find_input_child_window(ImVec2 pos)
{
    ImGuiContext* g = ImGui::GetCurrentContext();
    for (int i = g->Windows.Size - 1; i >= 0; --i)
    {
        ImGuiWindow* w = g->Windows[i];
        if (w && w->ParentWindow == ImGui::GetCurrentWindow() && w->ID != 0 && std::abs(w->Pos.x - pos.x) < 2.0f &&
            std::abs(w->Pos.y - pos.y) < 2.0f)
        {
            return w;
        }
    }
    return nullptr;
}

} // namespace

bool render_takt_code_editor(const char* id, std::string& text, const AnalysisResult& analysis, ImFont* mono_font,
                             ThemeMode theme, const UiPalette& pal, ImVec2 size, const CodeEditorOptions& options)
{
    ImGui::PushID(id);
    // Fonts are loaded at kMonoFontPx; Dear ImGui rasterizes any other size on demand, so text stays
    // sharp at every zoom level.
    ImGui::PushFont(mono_font, options.font_px);

    const float line_h = ImGui::GetTextLineHeight();
    // Room for three-digit line numbers at the current font size (more digits widen it).
    const size_t line_count = static_cast<size_t>(std::count(text.begin(), text.end(), '\n')) + 1;
    const std::string widest_number(std::max<size_t>(3, std::to_string(line_count).size()), '9');
    const float gutter_w = std::max(38.0f, ImGui::CalcTextSize(widest_number.c_str()).x + 14.0f);
    const ImGuiStyle& style = ImGui::GetStyle();
    const ImVec2 frame_pad = style.FramePadding;

    const ImVec2 outer_pos = ImGui::GetCursorScreenPos();
    const float total_w = std::max(140.0f, size.x);
    const float total_h = std::max(120.0f, size.y);
    const float editor_w = std::max(80.0f, total_w - gutter_w);
    const ImVec2 input_pos(outer_pos.x + gutter_w, outer_pos.y);

    // The text was replaced from outside (formatter, file reload): make an active widget pick it up.
    if (options.text_replaced)
    {
        if (ImGuiInputTextState* st = ImGui::GetInputTextState(ImGui::GetID("##Input")))
        {
            st->ReloadUserBufAndKeepSelection();
        }
    }

    // The real InputTextMultiline sits right of the gutter with invisible text; the colored text is
    // drawn on top of it.
    ImGui::SetCursorScreenPos(input_pos);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, pal.surface_alt);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
    // Undo/redo is the editor's document history (EditorState), not the text field's own, so the
    // formatter, visual edits and typing share one Ctrl+Z.
    ImGuiInputTextFlags flags = ImGuiInputTextFlags_AllowTabInput | ImGuiInputTextFlags_NoUndoRedo;
    if (options.soft_wrap)
    {
        flags |= ImGuiInputTextFlags_WordWrap;
    }
    // Dear ImGui keeps the edit state (cursor, selection) of the last edited field after it loses
    // focus. With word wrap, a new wrap width makes it draw that stale cursor into the current text,
    // which may be shorter by then (New, Open, Format): an out-of-bounds read. The state is rebuilt
    // from `text` on the next click anyway, so drop it while the field is not being edited.
    const ImGuiID field_id = ImGui::GetID("##Input");
    if (ImGui::GetActiveID() != field_id)
    {
        if (ImGuiInputTextState* stale = ImGui::GetInputTextState(field_id))
        {
            stale->ID = 0;
        }
    }
    const bool changed = ImGui::InputTextMultiline("##Input", &text, ImVec2(editor_w, total_h), flags);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);

    const ImGuiID input_id = ImGui::GetItemID();
    const bool active = ImGui::IsItemActive();
    if (options.focused_out)
    {
        *options.focused_out = active;
    }
    const bool hovered = ImGui::IsItemHovered();
    ImGuiWindow* child_win = find_input_child_window(input_pos);

    // InputTextMultiline wraps at the child's content width and always reserves the scrollbar.
    const float wrap_width = std::max(1.0f, editor_w - 2.0f * frame_pad.x - style.ScrollbarSize);
    const TextLayout layout = build_text_layout(text, options.soft_wrap, wrap_width);
    if (child_win && options.scroll_to_line >= 0)
    {
        // Put the line about a third from the top, like a jump in other editors.
        const int row = layout.row_of_offset(layout.offset_of_line_col(options.scroll_to_line, 0));
        const float target = static_cast<float>(row) * line_h - total_h * 0.3f;
        // Set directly (not SetScrollY, which applies next frame) so this frame's overlay matches.
        child_win->Scroll.y = std::clamp(target, 0.0f, child_win->ScrollMax.y);
    }
    const float scroll_x = child_win ? child_win->Scroll.x : 0.0f;
    const float scroll_y = child_win ? child_win->Scroll.y : 0.0f;
    const TextOverlay overlay{
        layout, text, ImVec2(input_pos.x + frame_pad.x - scroll_x, input_pos.y + frame_pad.y - scroll_y), line_h};
    const ImVec2 clip_min(input_pos.x + 1.0f, outer_pos.y + 1.0f);
    const ImVec2 clip_max(outer_pos.x + total_w - (child_win && child_win->ScrollbarY ? style.ScrollbarSize : 1.0f),
                          outer_pos.y + total_h - (child_win && child_win->ScrollbarX ? style.ScrollbarSize : 1.0f));

    // The scroll position can be stale for a frame after the text got shorter (New, Open): clamp.
    const int first_vis_row =
        std::clamp(static_cast<int>(std::floor(scroll_y / line_h)) - 1, 0, std::max(0, overlay.total_rows() - 1));
    const int last_vis_row =
        std::min(overlay.total_rows() - 1, static_cast<int>(std::ceil((scroll_y + total_h) / line_h)) + 1);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    draw_gutter(dl, overlay, outer_pos, ImVec2(gutter_w, total_h), first_vis_row, last_vis_row, pal);

    dl->PushClipRect(clip_min, clip_max, true);
    ImGuiInputTextState* state = active ? ImGui::GetInputTextState(input_id) : nullptr;
    const int cursor_offset = state ? std::clamp(state->GetCursorPos(), 0, static_cast<int>(text.size())) : 0;
    if (state)
    {
        // Subtle highlight of the caret's visual row
        const float cy = overlay.offset_pos(cursor_offset).y;
        const ImU32 line_hl = ImGui::ColorConvertFloat4ToU32(
            ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, theme == ThemeMode::Light ? 0.07f : 0.11f));
        dl->AddRectFilled(ImVec2(clip_min.x, cy), ImVec2(clip_max.x, cy + line_h), line_hl);
    }
    draw_highlighting(dl, overlay, analysis, overlay.row_start(first_vis_row), overlay.row_end(last_vis_row), theme,
                      pal);
    if (state && std::fmod(state->CursorAnim, 1.1f) < 0.65f)
    {
        // Crisp blinking caret
        const ImVec2 cpos = overlay.offset_pos(cursor_offset);
        dl->AddLine(ImVec2(cpos.x, cpos.y + 1.0f), ImVec2(cpos.x, cpos.y + line_h - 1.0f),
                    ImGui::ColorConvertFloat4ToU32(pal.accent), 1.8f);
    }
    dl->PopClipRect();

    const ImVec2 mouse = ImGui::GetMousePos();
    if (hovered && mouse.x >= clip_min.x && mouse.x <= clip_max.x && mouse.y >= clip_min.y && mouse.y <= clip_max.y)
    {
        show_hover_tooltip(overlay, analysis);
    }

    // Advance the layout cursor below the combined gutter+editor box
    ImGui::SetCursorScreenPos(ImVec2(outer_pos.x, outer_pos.y + total_h));
    ImGui::Dummy(ImVec2(total_w, 0.0f));

    ImGui::PopFont();
    ImGui::PopID();
    return changed;
}

} // namespace takt::ui
