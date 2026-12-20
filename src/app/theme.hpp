#pragma once

#include <imgui.h>

namespace takt::ui
{

enum class ThemeMode
{
    Light = 0,
    Dark = 1
};

struct UiPalette
{
    ImVec4 canvas_bg;
    ImVec4 surface_bg;
    ImVec4 surface_alt;
    ImVec4 border;
    ImVec4 accent;
    ImVec4 accent_soft;
    ImVec4 text_primary;
    ImVec4 text_muted;
    ImVec4 success;
    ImVec4 danger;
    ImVec4 page_shadow;
};

UiPalette get_palette(ThemeMode mode);
void apply_theme(ThemeMode mode);

struct UiFonts
{
    ImFont* sans = nullptr;
    ImFont* sans_bold = nullptr;
    ImFont* mono = nullptr;
};

UiFonts load_ui_fonts(float dpi_scale);

// Minimal Apple/Adwaita-style pill toggle / segmented button helper
bool pill_button(const char* label, bool active, const UiPalette& pal, ImVec2 size = ImVec2(0, 0));

} // namespace takt::ui
