#pragma once

// The desktop editor as a reusable object: window, renderer, Dear ImGui, audio and the per-frame
// UI. main.cpp drives it for the real program; the GUI tests (tests/gui/) drive the same object
// with Dear ImGui Test Engine.

#include "editor_state.hpp"
#include "font.hpp"
#include "layout.hpp"
#include "settings.hpp"
#include "sheet_viewport.hpp"
#include "synth.hpp"
#include "theme.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

struct SDL_Window;
struct SDL_Renderer;
union SDL_Event;

namespace takt::ui
{

class AudioEngine;
struct PendingDialogQueue;

namespace detail
{
// Converts the window coordinates of a mouse event to UI units (Dear ImGui's coordinates) by
// multiplying them with `inv_scale` = 1 / UI scale. Other events are left alone.
void scale_mouse_event(SDL_Event& event, float inv_scale);
} // namespace detail

// Reverse-DNS app identifier: Wayland app ID, X11 WM_CLASS and the name of the .desktop file and
// icon on Linux (packaging/linux).
inline constexpr const char* kAppId = "io.github.felixkimmerle.Takt";

struct AppOptions
{
    std::string file_path;   // empty: open the nocturne sample
    bool dark = false;       // overrides the theme from the settings
    bool dark_paper = false; // overrides the paper from the settings
    // Settings file to load at start and update whenever a setting changes. Empty: defaults, nothing
    // is saved (GUI tests, screenshots).
    std::filesystem::path settings_path;
    // > 0: use this UI scale instead of the monitor's (--ui-scale, GUI tests). The user's UI size
    // setting multiplies either.
    float ui_scale = 0.0f;
    EditorMode mode = EditorMode::Visual;
    double playhead_beat = -1.0; // >= 0: put the playhead there
    bool hidden_window = false;
    bool audio = true;
    bool never_idle = false; // render every frame instead of sleeping while nothing changes
    // false: build every frame but do not draw it (headless GUI tests, where nobody looks and the
    // software renderer is the slowest part). Font textures are still uploaded.
    bool draw_frames = true;

    // Called right after the Dear ImGui context exists, before the first frame (test engine setup).
    std::function<void()> on_imgui_ready;
};

class App
{
  public:
    App();
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    // Creates the window, renderer, Dear ImGui context and audio. False (with a message on stderr)
    // when SDL could not create them.
    bool init(const AppOptions& opts);

    // Handles events and draws one frame. Returns false once the user closed the window or
    // request_quit() was called. May return without drawing while idle.
    bool frame();

    // Tears everything down in reverse order. Safe to call twice.
    void shutdown();

    void request_quit()
    {
        quit_requested_ = true;
    }

    EditorState& editor()
    {
        return ed_;
    }
    Synthesizer& synth()
    {
        return synth_;
    }
    const SheetLayout& layout() const
    {
        return layout_;
    }
    SDL_Renderer* renderer() const
    {
        return renderer_;
    }

    // Runs after the frame is drawn and before it is presented (screenshots).
    std::function<void()> on_before_present;
    // Runs after the frame is presented (ImGuiTestEngine_PostSwap).
    std::function<void()> on_after_present;
    // Runs during shutdown() while the Dear ImGui context still exists (ImGuiTestEngine_Stop).
    std::function<void()> on_imgui_shutdown;

    // Turns drawing on or off (AppOptions::draw_frames), e.g. for a test that reads pixels.
    void set_draw_frames(bool draw)
    {
        opts_.draw_frames = draw;
    }

    // True when the embedded app icon decoded (whether the platform shows it is up to the platform).
    bool window_icon_set() const
    {
        return window_icon_set_;
    }

    // Current factor from logical UI units (all sizes in the code) to window coordinates.
    float ui_scale() const
    {
        return ui_scale_;
    }

  private:
    void draw_ui();
    void present_frame();
    void update_ui_scale();
    Settings current_settings() const;
    void save_settings_if_changed();

    AppOptions opts_;
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    bool sdl_ready_ = false;
    bool imgui_ready_ = false;
    float system_scale_ = 1.0f;  // monitor scale (or AppOptions::ui_scale), without pixel density
    float ui_scale_ = 1.0f;      // system_scale_ * the user's UI size
    float pixel_density_ = 1.0f; // framebuffer pixels per window coordinate (Retina, Wayland)
    uint32_t display_id_ = 0;    // SDL_DisplayID the UI size limit was computed for
    ImVec2 usable_size_{};       // usable area of that display (window coordinates), 0 if unknown
    Settings saved_settings_;
    UiFonts ui_fonts_{};
    FontBundle music_fonts_;
    Synthesizer synth_;
    std::unique_ptr<AudioEngine> audio_;
    EditorState ed_;
    ThemeMode applied_theme_ = ThemeMode::Light;
    SheetLayout layout_;
    PageTextureCache page_cache_;
    std::unique_ptr<PendingDialogQueue> dialog_queue_;
    float last_render_dpi_ = 0.0f;
    int active_frames_ = 8; // settle initial docking & ImGui hover states
    bool was_playing_ = false;
    bool quit_requested_ = false;
    bool window_icon_set_ = false;
};

} // namespace takt::ui
