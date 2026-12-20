#pragma once

// Helpers shared by the GUI tests: access to the running editor and screen positions of notes.

#include "app.hpp"
#include "takt_format.hpp"

#include <imgui.h>
#include <imgui_te_context.h>
#include <imgui_te_engine.h>

#include <filesystem>
#include <string>

namespace takt::gui_tests
{

extern ui::App* g_app;                        // the editor under test, set by main.cpp
extern std::filesystem::path g_settings_path; // its settings file (missing until a setting changes)

void register_tests(ImGuiTestEngine* engine);

inline ui::EditorState& editor()
{
    return g_app->editor();
}

// Replaces the document with `text` (as if opened from a file without a path) and waits until the
// sheet shows it.
inline void load_source(ImGuiTestContext* ctx, const std::string& text)
{
    ui::EditorState& ed = editor();
    ed.open_source(text, parse_takt(text));
    ed.current_file_path.clear();
    ed.clear_multi_selection();
    ctx->Yield(3);
}

// The laid-out event, or null.
inline const EventHit* find_event(size_t staff_idx, size_t measure_idx, size_t event_idx)
{
    for (const EventHit& eh : g_app->layout().events)
    {
        if (eh.staff_idx == staff_idx && eh.measure_idx == measure_idx && eh.event_idx == event_idx)
        {
            return &eh;
        }
    }
    return nullptr;
}

// Screen position of layout point (x, y) on a page, as drawn last frame.
inline ImVec2 to_screen(size_t page_idx, float x_pt, float y_pt)
{
    const ui::EditorState& ed = editor();
    if (page_idx >= ed.sheet_page_origins.size())
    {
        return ImVec2(-1.0f, -1.0f);
    }
    const ImVec2 origin = ed.sheet_page_origins[page_idx];
    return ImVec2(origin.x + x_pt * ed.zoom, origin.y + y_pt * ed.zoom);
}

// Screen position of a notehead (or the middle of a rest).
inline ImVec2 note_screen_pos(const EventHit& eh, size_t note = 0)
{
    if (note < eh.notes.size())
    {
        return to_screen(eh.page_idx, eh.notes[note].cx, eh.notes[note].cy);
    }
    return to_screen(eh.page_idx, eh.x_center, 0.5f * (eh.y0 + eh.y1));
}

// Perceived brightness of a colour, 0 (black) to 1 (white).
inline float luminance(const ImVec4& c)
{
    return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z;
}

} // namespace takt::gui_tests
