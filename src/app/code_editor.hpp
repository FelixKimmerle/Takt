#pragma once

#include "takt_lang.hpp"
#include "theme.hpp"

#include <imgui.h>
#include <string>

namespace takt::ui
{

struct CodeEditorOptions
{
    bool soft_wrap = true;       // wrap long lines at the editor width instead of scrolling sideways
    bool text_replaced = false;  // `text` was changed from outside this frame (formatter, file reload)
    bool* focused_out = nullptr; // set to whether the text field has keyboard focus
    float font_px = kMonoFontPx; // font size in logical pixels
    int scroll_to_line = -1;     // 0-based logical line to scroll into view this frame (-1: none)
};

// Highlight color of a .takt token kind in the given theme.
ImU32 token_color(TokenKind kind, ThemeMode theme);

// Syntax-highlighted, line-numbered .takt code editor backed by takt::analyze_takt().
// Returns true when `text` was modified by the user.
bool render_takt_code_editor(const char* id, std::string& text, const AnalysisResult& analysis, ImFont* mono_font,
                             ThemeMode theme, const UiPalette& pal, ImVec2 size, const CodeEditorOptions& options);

} // namespace takt::ui
