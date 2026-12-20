#pragma once

#include "takt_lang.hpp"
#include "theme.hpp"

#include <imgui.h>
#include <string>

namespace takt::ui
{

// Syntax-highlighted, line-numbered .takt code editor backed by takt::analyze_takt().
// Returns true when `text` was modified by the user.
bool render_takt_code_editor(const char* id, std::string& text, const AnalysisResult& analysis, ImFont* mono_font,
                             ThemeMode theme, const UiPalette& pal, ImVec2 size);

} // namespace takt::ui
