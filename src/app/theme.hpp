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
    ImVec4 sidebar_bg;
    ImVec4 surface_bg; // elevated card surface
    ImVec4 surface_alt;
    ImVec4 border;
    ImVec4 hairline; // ultra-subtle inset divider
    ImVec4 accent;
    ImVec4 accent_soft;
    ImVec4 text_primary;
    ImVec4 text_muted;
    ImVec4 success;
    ImVec4 danger;
    ImVec4 page_shadow;
    ImVec4 glass_top;
    ImVec4 glass_bot;
    ImVec4 glass_rim;
    ImVec4 glass_specular;
};

UiPalette get_palette(ThemeMode mode);
void apply_theme(ThemeMode mode);

struct UiFonts
{
    ImFont* sans = nullptr;
    ImFont* sans_bold = nullptr;
    ImFont* sans_small = nullptr;
    ImFont* mono = nullptr;
};

UiFonts load_ui_fonts(float dpi_scale);

// ---- Libadwaita / Apple HIG / Liquid Glass custom widgets ----

// Draws a translucent Liquid Glass capsule with ambient shadow, vertical frost gradient,
// top specular highlight, and luminous 1px rim.
void draw_glass_capsule(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, const UiPalette& pal, ThemeMode mode);

// Clean muted section header (no harsh horizontal ImGui divider line).
void section_heading(const char* label, const UiPalette& pal, ImFont* small_font = nullptr);

// AdwPreferencesGroup / macOS Inspector elevated rounded card (auto-sizes to contents).
void begin_card(const char* id, const UiPalette& pal, ThemeMode mode);
void end_card(const UiPalette& pal, ThemeMode mode);
void card_divider(const UiPalette& pal);

// Left-aligned label helper for Inspector rows (replaces ImGui's right-side labels).
void row_label(const char* label, const UiPalette& pal, float label_width = 78.0f);

// Native-style pill toggle switch row (AdwSwitchRow / macOS Toggle).
bool toggle_switch_row(const char* label, bool* value, const UiPalette& pal, ThemeMode mode);

// macOS / AdwViewSwitcher recessed segmented control with elevated active pill.
bool segmented_control(const char* id, const char* const* labels, int count, int* current_idx, const UiPalette& pal,
                       ThemeMode mode, float height = 30.0f);

// Minimal borderless-idle / accent-active pill button for tool palettes & tags.
bool pill_button(const char* label, bool active, const UiPalette& pal, ImVec2 size = ImVec2(0, 0),
                 ThemeMode mode = ThemeMode::Light);

// Thin Apple/Adwaita track slider with circular white thumb.
bool thin_slider_int(const char* id, int* value, int min_v, int max_v, const UiPalette& pal, ThemeMode mode,
                     float width = 92.0f);

// Crisp vector transport buttons (Play/Pause triangle/bars, Stop square).
bool play_pause_button(const char* id, bool is_playing, const UiPalette& pal, float diameter = 28.0f);
bool stop_icon_button(const char* id, const UiPalette& pal, float diameter = 26.0f);

} // namespace takt::ui
