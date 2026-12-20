#pragma once

// The desktop editor as a reusable object: window, renderer, Dear ImGui, audio and the per-frame
// UI. main.cpp drives it for the real program; the GUI tests (tests/gui/) drive the same object
// with Dear ImGui Test Engine.

#include "editor_state.hpp"
#include "font.hpp"
#include "layout.hpp"
#include "sheet_viewport.hpp"
#include "synth.hpp"
#include "theme.hpp"

#include <functional>
#include <memory>
#include <string>

struct SDL_Window;
struct SDL_Renderer;

namespace takt::ui
{

class AudioEngine;
struct PendingDialogQueue;

struct AppOptions
{
    std::string file_path; // empty: open the nocturne sample
    bool dark = false;
    bool dark_paper = false;
    EditorMode mode = EditorMode::Visual;
    double playhead_beat = -1.0; // >= 0: put the playhead there
    bool hidden_window = false;
    bool audio = true;
    bool never_idle = false; // render every frame instead of sleeping while nothing changes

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

  private:
    void draw_ui();

    AppOptions opts_;
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    bool sdl_ready_ = false;
    bool imgui_ready_ = false;
    float display_scale_ = 1.0f;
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
};

} // namespace takt::ui
