#pragma once

#include "editor_state.hpp"
#include "font.hpp"
#include "layout.hpp"
#include "synth.hpp"
#include "theme.hpp"

#include <SDL3/SDL.h>

namespace takt::ui
{

// UI-to-shell action flags raised by panels and handled by the main application loop.
struct UiActionRequests
{
    bool open_file_dialog = false;
    bool save_file_as_dialog = false;
    bool save_file_quick = false;
    bool export_browse_dialog = false;
    bool open_export_modal = false;
    bool vsync_changed = false;
};

LayoutOptions build_layout_options(const EditorState& ed);

// Toggles the tie of the selected note; explains in the status line why a tie is not possible.
void toggle_tie(EditorState& ed);

void draw_header_bar(EditorState& ed, Synthesizer& synth, const UiFonts& ui_fonts, const UiPalette& pal, double now_sec,
                     float header_height, UiActionRequests& actions);

void draw_palette_panel(EditorState& ed, const UiFonts& ui_fonts, const UiPalette& pal);

void draw_inspector_panel(EditorState& ed, const UiFonts& ui_fonts, const UiPalette& pal, UiActionRequests& actions);

void draw_source_panel(EditorState& ed, const UiFonts& ui_fonts, const UiPalette& pal);

void draw_export_modal(EditorState& ed, const FontBundle& music_fonts, const UiPalette& pal, double now_sec,
                       UiActionRequests& actions);

} // namespace takt::ui
