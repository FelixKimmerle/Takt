#include "app.hpp"

#include "audio_engine.hpp"
#include "export.hpp"
#include "file_dialogs.hpp"
#include "panels.hpp"
#include "score.hpp"
#include "takt_format.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <string>
#include <utility>

namespace takt::ui
{

namespace
{

template <PendingPath PendingDialogQueue::* Slot>
void SDLCALL on_dialog_result(void* userdata, const char* const* filelist, int /*filter*/)
{
    static_cast<PendingDialogQueue*>(userdata)->store(Slot, filelist);
}

void setup_dock_layout(ImGuiID dockspace_id, EditorMode mode)
{
    ImGui::DockBuilderRemoveNode(dockspace_id);
    ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspace_id, ImGui::GetMainViewport()->WorkSize);

    ImGuiID main_id = dockspace_id;
    // Side panels get fixed widths in UI units (their contents are laid out for them); the sheet,
    // the central node, takes the rest and absorbs later window and UI size changes.
    const float total_w = ImGui::GetMainViewport()->WorkSize.x;
    auto split = [&](ImGuiDir dir, float width)
    {
        const ImGuiDockNode* node = ImGui::DockBuilderGetNode(main_id);
        const float node_w = node ? node->Size.x : total_w;
        const float ratio = std::clamp(width / std::max(1.0f, node_w), 0.12f, 0.4f);
        return ImGui::DockBuilderSplitNode(main_id, dir, ratio, nullptr, &main_id);
    };
    auto hide_tabs = [](ImGuiID node_id)
    {
        if (ImGuiDockNode* node = ImGui::DockBuilderGetNode(node_id))
        {
            node->LocalFlags |= static_cast<ImGuiDockNodeFlags>(ImGuiDockNodeFlags_AutoHideTabBar) |
                                static_cast<ImGuiDockNodeFlags>(ImGuiDockNodeFlags_NoWindowMenuButton);
        }
    };

    if (mode == EditorMode::Visual)
    {
        ImGuiID left_id = split(ImGuiDir_Left, 252.0f);
        ImGuiID right_id = split(ImGuiDir_Right, 268.0f);
        ImGui::DockBuilderDockWindow("Palette", left_id);
        ImGui::DockBuilderDockWindow("Inspector", right_id);
        ImGui::DockBuilderDockWindow("Sheet", main_id);
        hide_tabs(left_id);
        hide_tabs(right_id);
        hide_tabs(main_id);
    }
    else if (mode == EditorMode::SimpleSource)
    {
        ImGuiID left_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Left, 0.38f, nullptr, &main_id);
        ImGui::DockBuilderDockWindow("Source (.takt)", left_id);
        ImGui::DockBuilderDockWindow("Sheet", main_id);
        hide_tabs(left_id);
        hide_tabs(main_id);
    }
    else
    {
        ImGuiID left_id = split(ImGuiDir_Left, 238.0f);
        ImGuiID right_id = split(ImGuiDir_Right, 268.0f);
        ImGuiID bottom_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Down, 0.28f, nullptr, &main_id);
        ImGui::DockBuilderDockWindow("Palette", left_id);
        ImGui::DockBuilderDockWindow("Inspector", right_id);
        ImGui::DockBuilderDockWindow("Source (.takt)", bottom_id);
        ImGui::DockBuilderDockWindow("Sheet", main_id);
        hide_tabs(left_id);
        hide_tabs(right_id);
        hide_tabs(bottom_id);
        hide_tabs(main_id);
    }

    ImGui::DockBuilderFinish(dockspace_id);
}

// Remembers the folder of a file the user opened or saved, so the next dialog starts there.
void remember_dialog_dir(EditorState& ed, const std::string& file_path)
{
    if (std::string folder = parent_folder(file_path); !folder.empty())
    {
        ed.dialog_dir = std::move(folder);
    }
}

std::string default_export_location(const EditorState& ed)
{
    return export_location(ed.export_path, ed.current_file_path, dialog_start_dir(ed.dialog_dir));
}

void record_file_mtime(EditorState& ed, const std::string& path)
{
    std::error_code ec;
    const auto mtime = std::filesystem::last_write_time(path, ec);
    if (!ec)
    {
        ed.last_file_mtime = mtime;
        ed.has_file_mtime = true;
    }
}

bool open_file(EditorState& ed, const std::string& path, std::string* err)
{
    takt::ParseResult parsed;
    std::string file_text;
    if (!takt::load_takt_file(path, parsed, err, &file_text))
    {
        return false;
    }
    ed.open_source(std::move(file_text), std::move(parsed));
    ed.current_file_path = path;
    record_file_mtime(ed, path);
    remember_dialog_dir(ed, path);
    ed.export_path = default_export_location(ed); // exports default to next to the score
    return true;
}

void save_file(EditorState& ed, const std::string& path, double now_sec)
{
    std::string err;
    if (takt::save_takt_source(path, ed.takt_source, &err))
    {
        ed.current_file_path = path;
        record_file_mtime(ed, path);
        remember_dialog_dir(ed, path);
        ed.set_status("Saved " + path, now_sec);
    }
    else
    {
        ed.set_status("Save failed: " + err, now_sec);
    }
}

// Live reload: picks up saves from Helix or another editor. Returns true when the file was reloaded.
bool reload_if_changed_on_disk(EditorState& ed)
{
    if (!ed.watch_file || ed.current_file_path.empty())
    {
        return false;
    }
    std::error_code ec;
    const auto mtime = std::filesystem::last_write_time(ed.current_file_path, ec);
    if (ec || (ed.has_file_mtime && mtime == ed.last_file_mtime))
    {
        return false;
    }
    ed.last_file_mtime = mtime;
    ed.has_file_mtime = true;
    std::string text;
    if (!read_text_file(ed.current_file_path, text) || !ed.replace_source_text(std::move(text)))
    {
        return false; // unreadable, or only the timestamp changed (no undo step then)
    }
    ed.set_status("Reloaded " + std::filesystem::path(ed.current_file_path).filename().string(), ImGui::GetTime(), 2.5);
    return true;
}

// Applies the results of native file dialogs that finished since the last frame.
void drain_dialog_results(PendingDialogQueue& queue, EditorState& ed)
{
    std::lock_guard<std::mutex> lk(queue.mu);
    const double now_sec = ImGui::GetTime();
    if (queue.open.ready)
    {
        queue.open.ready = false;
        std::string err;
        if (open_file(ed, queue.open.path, &err))
        {
            ed.set_status("Opened " + ed.current_file_path, now_sec);
        }
        else
        {
            ed.set_status("Open failed: " + err, now_sec);
        }
    }
    if (queue.save.ready)
    {
        queue.save.ready = false;
        std::string path = queue.save.path;
        if (std::filesystem::path(path).extension().empty())
        {
            path += ".takt";
        }
        save_file(ed, path, now_sec);
    }
    if (queue.export_target.ready)
    {
        queue.export_target.ready = false;
        ed.export_path = queue.export_target.path;
        remember_dialog_dir(ed, ed.export_path);
        const int fmt = export_format_for_extension(std::filesystem::path(ed.export_path).extension().string());
        if (fmt >= 0)
        {
            ed.export_format_idx = fmt;
        }
    }
}

// Full-window host (below the header bar) for the docked panels.
void draw_dock_host(EditorState& ed, float header_h)
{
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x, vp->Pos.y + header_h));
    ImGui::SetNextWindowSize(ImVec2(vp->Size.x, vp->Size.y - header_h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("##DockHost", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoDocking);
    ImGui::PopStyleVar(3);

    const ImGuiID dockspace_id = ImGui::GetID("TaktDockSpace");
    if (ed.request_reset_dock)
    {
        setup_dock_layout(dockspace_id, ed.mode);
        ed.request_reset_dock = false;
    }
    ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::End();
}

// Runs the shell actions the UI requested this frame (file dialogs, quick save, VSync).
void run_deferred_actions(UiActionRequests& actions, EditorState& ed, SDL_Window* window, SDL_Renderer* renderer,
                          PendingDialogQueue& queue, double now_sec)
{
    static const SDL_DialogFileFilter kTaktFilters[] = {{"Takt Score (*.takt)", "takt"}, {"All Files", "*"}};
    static const SDL_DialogFileFilter kExportFilters[] = {
        {"PDF Document (*.pdf)", "pdf"}, {"SVG Vector (*.svg)", "svg"}, {"PNG Image (*.png)", "png"},
        {"JPEG Image (*.jpg)", "jpg"},   {"MP3 Audio (*.mp3)", "mp3"},  {"Takt Score (*.takt)", "takt"},
    };

    if (actions.vsync_changed)
    {
        SDL_SetRenderVSync(renderer, ed.vsync ? 1 : 0);
    }
    if (actions.open_file_dialog)
    {
        const std::string location = folder_location(dialog_start_dir(ed.dialog_dir));
        SDL_ShowOpenFileDialog(on_dialog_result<&PendingDialogQueue::open>, &queue, window, kTaktFilters,
                               SDL_arraysize(kTaktFilters), location.c_str(), false);
    }
    if (actions.save_file_quick)
    {
        if (ed.current_file_path.empty())
        {
            actions.save_file_as_dialog = true;
        }
        else
        {
            save_file(ed, ed.current_file_path, now_sec);
        }
    }
    if (actions.save_file_as_dialog)
    {
        const std::string location =
            save_as_location(ed.current_file_path, ed.score.title, dialog_start_dir(ed.dialog_dir));
        SDL_ShowSaveFileDialog(on_dialog_result<&PendingDialogQueue::save>, &queue, window, kTaktFilters,
                               SDL_arraysize(kTaktFilters), location.c_str());
    }
    if (actions.export_browse_dialog)
    {
        const std::string location = default_export_location(ed);
        SDL_ShowSaveFileDialog(on_dialog_result<&PendingDialogQueue::export_target>, &queue, window, kExportFilters,
                               SDL_arraysize(kExportFilters), location.c_str());
    }
}

// The operating system's UI scale for the window. On Windows and X11 window coordinates are
// physical pixels and the display scale is the user's setting (2.0 at 200 %). On macOS and Wayland
// window coordinates are already logical and the display scale is the pixel density, which Dear
// ImGui handles as framebuffer scale; the quotient is 1 there.
float system_ui_scale(SDL_Window* window)
{
    const float display = SDL_GetWindowDisplayScale(window);
    const float density = SDL_GetWindowPixelDensity(window);
    const float scale = (display > 0.0f && density > 0.0f) ? display / density : 1.0f;
    return std::clamp(scale, 0.5f, 4.0f);
}

} // namespace

void detail::scale_mouse_event(SDL_Event& event, float inv_scale)
{
    switch (event.type)
    {
    case SDL_EVENT_MOUSE_MOTION:
        event.motion.x *= inv_scale;
        event.motion.y *= inv_scale;
        event.motion.xrel *= inv_scale;
        event.motion.yrel *= inv_scale;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        event.button.x *= inv_scale;
        event.button.y *= inv_scale;
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        event.wheel.mouse_x *= inv_scale;
        event.wheel.mouse_y *= inv_scale;
        break;
    default:
        break;
    }
}

namespace
{

// The SDL backend places the IME candidate window at Dear ImGui's text cursor, which is in UI units;
// this wrapper converts it to window coordinates first.
using SetImeDataFn = void (*)(ImGuiContext*, ImGuiViewport*, ImGuiPlatformImeData*);
SetImeDataFn g_backend_set_ime_data = nullptr;
float g_ime_scale = 1.0f;

void set_ime_data_scaled(ImGuiContext* ctx, ImGuiViewport* viewport, ImGuiPlatformImeData* data)
{
    ImGuiPlatformImeData scaled = *data;
    scaled.InputPos = ImVec2(data->InputPos.x * g_ime_scale, data->InputPos.y * g_ime_scale);
    scaled.InputLineHeight = data->InputLineHeight * g_ime_scale;
    g_backend_set_ime_data(ctx, viewport, &scaled);
}

// The app icon (assets/icons, embedded by the build) in several sizes; the window manager picks one.
// Returns whether the embedded PNGs decoded. Setting the icon may still fail quietly: Wayland
// compositors like GNOME (and the offscreen test driver) take it from the .desktop file instead.
bool set_window_icon(SDL_Window* window)
{
    static constexpr unsigned char k16[] = {
#include "takt_icon_16.inc"
    };
    static constexpr unsigned char k32[] = {
#include "takt_icon_32.inc"
    };
    static constexpr unsigned char k48[] = {
#include "takt_icon_48.inc"
    };
    static constexpr unsigned char k256[] = {
#include "takt_icon_256.inc"
    };
    auto load = [](const unsigned char* data, size_t size)
    {
        return SDL_LoadPNG_IO(SDL_IOFromConstMem(data, size), /*closeio=*/true);
    };
    SDL_Surface* icon = load(k256, sizeof(k256));
    if (!icon)
    {
        std::fprintf(stderr, "Warning: could not load the window icon: %s\n", SDL_GetError());
        return false;
    }
    for (const auto& [data, size] : {std::pair{k16, sizeof(k16)}, {k32, sizeof(k32)}, {k48, sizeof(k48)}})
    {
        if (SDL_Surface* smaller = load(data, size))
        {
            SDL_AddSurfaceAlternateImage(icon, smaller);
            SDL_DestroySurface(smaller); // the main surface keeps a reference
        }
    }
    SDL_SetWindowIcon(window, icon);
    SDL_DestroySurface(icon);
    return true;
}

// True when a window close or quit was requested.
bool is_quit_event(const SDL_Event& event, SDL_Window* window)
{
    return event.type == SDL_EVENT_QUIT ||
           (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == SDL_GetWindowID(window));
}

} // namespace

App::App() : audio_(std::make_unique<AudioEngine>()), dialog_queue_(std::make_unique<PendingDialogQueue>())
{
}

App::~App()
{
    shutdown();
}

bool App::init(const AppOptions& opts)
{
    opts_ = opts;
    // The identifier is the Wayland app ID / X11 WM_CLASS: desktops match it to takt's .desktop
    // file (packaging/linux) for the name and icon in the dock and task switcher.
    SDL_SetAppMetadata("Takt", nullptr, kAppId);
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }
    sdl_ready_ = true;

    SDL_WindowFlags win_flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (opts.hidden_window)
    {
        win_flags |= SDL_WINDOW_HIDDEN;
    }
    window_ = SDL_CreateWindow("Takt - Sheet Music Editor", 1440, 900, win_flags);
    if (!window_)
    {
        std::fprintf(stderr, "Failed to create SDL3 window: %s\n", SDL_GetError());
        shutdown();
        return false;
    }
    window_icon_set_ = set_window_icon(window_);
    const Settings settings = opts.settings_path.empty() ? Settings{} : load_settings(opts.settings_path);
    ed_.theme = opts.dark ? ThemeMode::Dark : settings.theme;
    ed_.dark_paper = opts.dark_paper || opts.dark || settings.dark_paper;
    ed_.ui_size = settings.ui_size;
    ed_.source_font_px = settings.source_font_px;
    ed_.vsync = settings.vsync;
    ed_.power_save_idle = settings.power_save_idle;
    ed_.watch_file = settings.live_file_reload;

    // The window size above is in logical units; on Windows/X11 at 200 % it must be twice as many
    // window coordinates. Done before the renderer exists, whose target keeps its first size on some
    // drivers. Hidden (test) windows are not clamped to the screen, so tests see the same layout
    // on every machine.
    update_ui_scale();
    if (system_scale_ != 1.0f)
    {
        int w = static_cast<int>(1440.0f * system_scale_);
        int h = static_cast<int>(900.0f * system_scale_);
        SDL_Rect usable{};
        if (!opts.hidden_window && SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window_), &usable))
        {
            w = std::min(w, usable.w);
            h = std::min(h, usable.h);
        }
        SDL_SetWindowSize(window_, w, h);
        if (!opts.hidden_window)
        {
            SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
    }
    renderer_ = SDL_CreateRenderer(window_, nullptr);
    if (!renderer_)
    {
        std::fprintf(stderr, "Failed to create SDL3 renderer: %s\n", SDL_GetError());
        shutdown();
        return false;
    }
    SDL_SetRenderVSync(renderer_, ed_.vsync ? 1 : 0);

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;
    ui_fonts_ = load_ui_fonts();
    ImGui_ImplSDL3_InitForSDLRenderer(window_, renderer_);
    ImGui_ImplSDLRenderer3_Init(renderer_);
    ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    g_backend_set_ime_data = platform_io.Platform_SetImeDataFn;
    if (g_backend_set_ime_data)
    {
        platform_io.Platform_SetImeDataFn = set_ime_data_scaled;
    }
    imgui_ready_ = true;
    if (opts.on_imgui_ready)
    {
        opts.on_imgui_ready();
    }

    std::string font_err;
    if (!music_fonts_.load_default(&font_err))
    {
        std::fprintf(stderr, "Warning: failed to load default fonts: %s\n", font_err.c_str());
    }

    if (opts.audio)
    {
        audio_->init(&synth_);
    }

    ed_.synth = &synth_;
    ed_.mode = opts.mode;
    apply_theme(ed_.theme);
    applied_theme_ = ed_.theme;

    std::string open_err;
    if (opts.file_path.empty() || !open_file(ed_, opts.file_path, &open_err))
    {
        ed_.set_score(make_sample_piano_nocturne());
        if (!opts.file_path.empty())
        {
            ed_.set_status("Could not open file: " + open_err, ImGui::GetTime());
        }
    }

    if (opts.playhead_beat >= 0.0)
    {
        synth_.load_score(ed_.score);
        synth_.seek_beat(opts.playhead_beat);
        ed_.synth_dirty = false;
    }
    // Command line overrides (--dark) apply to this session only and are not written back.
    saved_settings_ = current_settings();
    return true;
}

void App::update_ui_scale()
{
    const float system_scale =
        opts_.ui_scale > 0.0f ? std::clamp(opts_.ui_scale, 0.5f, 4.0f) : system_ui_scale(window_);
    const SDL_DisplayID display = SDL_GetDisplayForWindow(window_);
    if (system_scale != system_scale_ || display != display_id_)
    {
        // The largest UI size that still leaves the window kMinUiW x kMinUiH UI units on this screen
        // (the layout is made for at least that). Hidden test windows are not limited.
        system_scale_ = system_scale;
        display_id_ = display;
        ed_.max_ui_size = kMaxUiSize;
        SDL_Rect usable{};
        if (!opts_.hidden_window && SDL_GetDisplayUsableBounds(display, &usable) && usable.w > 0 && usable.h > 0)
        {
            const float fit = std::min(static_cast<float>(usable.w) / kMinUiW, static_cast<float>(usable.h) / kMinUiH);
            ed_.max_ui_size = std::clamp(fit / system_scale_, 1.0f, kMaxUiSize);
            usable_size_ = ImVec2(static_cast<float>(usable.w), static_cast<float>(usable.h));
        }
    }
    ed_.ui_size = std::clamp(ed_.ui_size, kMinUiSize, ed_.max_ui_size);
    pixel_density_ = std::max(0.25f, SDL_GetWindowPixelDensity(window_));
    const float scale = system_scale_ * ed_.ui_size;
    if (scale != ui_scale_)
    {
        ui_scale_ = scale;
        active_frames_ = std::max(active_frames_, 3); // redraw a few frames at the new size
        int min_w = static_cast<int>(kMinUiW * scale);
        int min_h = static_cast<int>(kMinUiH * scale);
        if (usable_size_.x > 0.0f)
        {
            min_w = std::min(min_w, static_cast<int>(usable_size_.x));
            min_h = std::min(min_h, static_cast<int>(usable_size_.y));
        }
        SDL_SetWindowMinimumSize(window_, min_w, min_h);
    }
    g_ime_scale = ui_scale_;
}

Settings App::current_settings() const
{
    return Settings{
        .theme = ed_.theme,
        .dark_paper = ed_.dark_paper,
        .ui_size = ed_.ui_size,
        .source_font_px = ed_.source_font_px,
        .vsync = ed_.vsync,
        .power_save_idle = ed_.power_save_idle,
        .live_file_reload = ed_.watch_file,
    };
}

void App::save_settings_if_changed()
{
    const Settings now = current_settings();
    if (now == saved_settings_)
    {
        return;
    }
    saved_settings_ = now; // also on failure: retrying every frame would not help
    if (!opts_.settings_path.empty() && !save_settings(opts_.settings_path, now))
    {
        std::fprintf(stderr, "Warning: could not save settings to %s\n", path_to_utf8(opts_.settings_path).c_str());
    }
}

bool App::frame()
{
    if (quit_requested_)
    {
        return false;
    }
    update_ui_scale(); // follows the window to monitors with another scale, and the UI size setting
    const bool reloaded_from_disk = reload_if_changed_on_disk(ed_);
    if (reloaded_from_disk)
    {
        active_frames_ = 6;
    }

    const bool need_continuous_render = opts_.never_idle || synth_.is_playing() || ed_.dragging_note ||
                                        ed_.layout_dirty || ed_.textures_dirty || dialog_queue_->any_pending() ||
                                        reloaded_from_disk || (ImGui::GetTime() < ed_.status_msg_until) ||
                                        ImGui::GetIO().WantTextInput || (active_frames_ > 0);

    // Event-driven idle sleep: when static, wait up to 200ms and skip redundant redraws (~0% CPU/GPU).
    bool running = true;
    SDL_Event event;
    if (ed_.power_save_idle && !need_continuous_render)
    {
        if (!SDL_WaitEventTimeout(&event, 200))
        {
            return true;
        }
        active_frames_ = 6;
        detail::scale_mouse_event(event, 1.0f / ui_scale_);
        ImGui_ImplSDL3_ProcessEvent(&event);
        running = !is_quit_event(event, window_);
    }
    while (SDL_PollEvent(&event))
    {
        active_frames_ = 6;
        detail::scale_mouse_event(event, 1.0f / ui_scale_);
        ImGui_ImplSDL3_ProcessEvent(&event);
        running = running && !is_quit_event(event, window_);
    }
    if (!running)
    {
        return false;
    }
    if (active_frames_ > 0)
    {
        --active_frames_;
    }

    drain_dialog_results(*dialog_queue_, ed_);

    // Rebuild layout, playback timeline, and cached page textures only when dirty
    if (ed_.layout_dirty)
    {
        layout_ = layout_score(ed_.score, music_fonts_, build_layout_options(ed_));
        ed_.layout_dirty = false;
        ed_.textures_dirty = true;
    }
    if (ed_.synth_dirty)
    {
        synth_.load_score(ed_.score);
        ed_.synth_dirty = false;
    }
    // Page textures at the pixel size they appear on screen (one point is zoom UI units).
    const float target_dpi = std::clamp(72.0f * ed_.zoom * ui_scale_ * pixel_density_, 96.0f, 300.0f);
    if (ed_.textures_dirty || std::abs(target_dpi - last_render_dpi_) > 22.0f)
    {
        page_cache_.rebuild(renderer_, layout_, music_fonts_, target_dpi);
        last_render_dpi_ = target_dpi;
        ed_.textures_dirty = false;
    }

    // Theme switches are applied here, between frames, never inside a style push scope.
    if (ed_.theme != applied_theme_)
    {
        apply_theme(ed_.theme);
        applied_theme_ = ed_.theme;
    }

    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    // The UI scale works like extra pixel density: Dear ImGui lays out in logical units on a display
    // that many times smaller, and the renderer and font rasterizer draw at the full resolution.
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(io.DisplaySize.x / ui_scale_, io.DisplaySize.y / ui_scale_);
    io.DisplayFramebufferScale =
        ImVec2(io.DisplayFramebufferScale.x * ui_scale_, io.DisplayFramebufferScale.y * ui_scale_);
    ImGui::NewFrame();
    draw_ui();

    ImGui::Render();
    if (opts_.draw_frames)
    {
        present_frame();
    }
    else
    {
        // Nothing is drawn, but new glyphs still have to reach the font texture.
        if (ImVector<ImTextureData*>* textures = ImGui::GetDrawData()->Textures)
        {
            for (ImTextureData* tex : *textures)
            {
                if (tex->Status != ImTextureStatus_OK)
                {
                    ImGui_ImplSDLRenderer3_UpdateTexture(tex);
                }
            }
        }
    }
    if (on_after_present)
    {
        on_after_present();
    }

    if (was_playing_ && !synth_.is_playing())
    {
        active_frames_ = std::max(active_frames_, 3);
    }
    was_playing_ = synth_.is_playing();
    save_settings_if_changed();
    return !quit_requested_;
}

void App::present_frame()
{
    const UiPalette pal = get_palette(ed_.theme);
    SDL_SetRenderDrawColor(renderer_, static_cast<uint8_t>(pal.canvas_bg.x * 255.0f),
                           static_cast<uint8_t>(pal.canvas_bg.y * 255.0f),
                           static_cast<uint8_t>(pal.canvas_bg.z * 255.0f), 255);
    SDL_RenderClear(renderer_);
    // Dear ImGui's vertices are in UI units; the renderer scales them to framebuffer pixels.
    const ImVec2 fb_scale = ImGui::GetDrawData()->FramebufferScale;
    SDL_SetRenderScale(renderer_, fb_scale.x, fb_scale.y);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer_);
    SDL_SetRenderScale(renderer_, 1.0f, 1.0f);
    if (on_before_present)
    {
        on_before_present();
    }
    SDL_RenderPresent(renderer_);
}

void App::draw_ui()
{
    const UiPalette pal = get_palette(ed_.theme);
    const double now_sec = ImGui::GetTime();
    UiActionRequests actions{};

    handle_global_shortcuts(ed_, synth_, now_sec, actions);
    ed_.source_editor_focused = false; // set again by the Source panel if it is drawn and focused

    constexpr float kHeaderH = 52.0f;
    draw_header_bar(ed_, synth_, ui_fonts_, pal, now_sec, kHeaderH, actions);
    draw_dock_host(ed_, kHeaderH);

    if (ed_.mode == EditorMode::Visual || ed_.mode == EditorMode::Studio)
    {
        draw_palette_panel(ed_, ui_fonts_, pal);
        draw_inspector_panel(ed_, ui_fonts_, pal, actions);
    }
    if (ed_.mode == EditorMode::SimpleSource || ed_.mode == EditorMode::Studio)
    {
        draw_source_panel(ed_, ui_fonts_, pal);
    }
    draw_sheet_viewport(ed_, synth_, layout_, page_cache_, pal);
    draw_export_modal(ed_, music_fonts_, pal, now_sec, actions);

    run_deferred_actions(actions, ed_, window_, renderer_, *dialog_queue_, now_sec);
}

void App::shutdown()
{
    audio_->shutdown();
    page_cache_.clear();
    if (imgui_ready_)
    {
        if (on_imgui_shutdown)
        {
            on_imgui_shutdown();
        }
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        imgui_ready_ = false;
    }
    if (renderer_)
    {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_)
    {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    if (sdl_ready_)
    {
        SDL_Quit();
        sdl_ready_ = false;
    }
}

} // namespace takt::ui
