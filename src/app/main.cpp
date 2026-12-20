#include "audio_engine.hpp"
#include "editor_state.hpp"
#include "export.hpp"
#include "font.hpp"
#include "layout.hpp"
#include "panels.hpp"
#include "score.hpp"
#include "sheet_viewport.hpp"
#include "synth.hpp"
#include "takt_format.hpp"
#include "theme.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>

namespace
{

struct StartupOptions
{
    bool headless = false;
    std::string file_path;
    std::string screenshot_path;
    bool dark = false;
    bool dark_paper = false;
    takt::ui::EditorMode mode = takt::ui::EditorMode::Visual;
    double playhead_beat = -1.0;
};

StartupOptions parse_cli_args(int argc, char** argv)
{
    StartupOptions opts;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--headless") == 0)
        {
            opts.headless = true;
        }
        else if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc)
        {
            opts.screenshot_path = argv[++i];
        }
        else if (std::strcmp(argv[i], "--dark") == 0)
        {
            opts.dark = true;
        }
        else if (std::strcmp(argv[i], "--dark-paper") == 0)
        {
            opts.dark_paper = true;
        }
        else if (std::strcmp(argv[i], "--mode") == 0 && i + 1 < argc)
        {
            const char* mode_str = argv[++i];
            if (std::strcmp(mode_str, "simple") == 0)
            {
                opts.mode = takt::ui::EditorMode::SimpleSource;
            }
            else if (std::strcmp(mode_str, "studio") == 0)
            {
                opts.mode = takt::ui::EditorMode::Studio;
            }
            else
            {
                opts.mode = takt::ui::EditorMode::Visual;
            }
        }
        else if (std::strcmp(argv[i], "--playhead") == 0 && i + 1 < argc)
        {
            opts.playhead_beat = std::stod(argv[++i]);
        }
        else if (argv[i][0] != '-')
        {
            opts.file_path = argv[i];
        }
    }
    return opts;
}

// A file path chosen in a native dialog.
struct PendingPath
{
    bool ready = false;
    std::string path;
};

// Native OS file dialog callbacks execute on a background thread; results are queued safely.
struct PendingDialogQueue
{
    std::mutex mu;
    PendingPath open;
    PendingPath save;
    PendingPath export_target;

    bool any_pending()
    {
        std::lock_guard<std::mutex> lk(mu);
        return open.ready || save.ready || export_target.ready;
    }
};

template <PendingPath PendingDialogQueue::* Slot>
void SDLCALL on_dialog_result(void* userdata, const char* const* filelist, int /*filter*/)
{
    auto* q = static_cast<PendingDialogQueue*>(userdata);
    if (q && filelist && filelist[0])
    {
        std::lock_guard<std::mutex> lk(q->mu);
        (q->*Slot).path = filelist[0];
        (q->*Slot).ready = true;
    }
}

void setup_dock_layout(ImGuiID dockspace_id, takt::ui::EditorMode mode)
{
    ImGui::DockBuilderRemoveNode(dockspace_id);
    ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspace_id, ImGui::GetMainViewport()->WorkSize);

    ImGuiID main_id = dockspace_id;
    auto hide_tabs = [](ImGuiID node_id)
    {
        if (ImGuiDockNode* node = ImGui::DockBuilderGetNode(node_id))
        {
            node->LocalFlags |= static_cast<ImGuiDockNodeFlags>(ImGuiDockNodeFlags_AutoHideTabBar) |
                                static_cast<ImGuiDockNodeFlags>(ImGuiDockNodeFlags_NoWindowMenuButton);
        }
    };

    if (mode == takt::ui::EditorMode::Visual)
    {
        ImGuiID left_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Left, 0.175f, nullptr, &main_id);
        ImGuiID right_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Right, 0.225f, nullptr, &main_id);
        ImGui::DockBuilderDockWindow("Palette", left_id);
        ImGui::DockBuilderDockWindow("Inspector", right_id);
        ImGui::DockBuilderDockWindow("Sheet", main_id);
        hide_tabs(left_id);
        hide_tabs(right_id);
        hide_tabs(main_id);
    }
    else if (mode == takt::ui::EditorMode::SimpleSource)
    {
        ImGuiID left_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Left, 0.38f, nullptr, &main_id);
        ImGui::DockBuilderDockWindow("Source (.takt)", left_id);
        ImGui::DockBuilderDockWindow("Sheet", main_id);
        hide_tabs(left_id);
        hide_tabs(main_id);
    }
    else
    {
        ImGuiID left_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Left, 0.165f, nullptr, &main_id);
        ImGuiID right_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Right, 0.22f, nullptr, &main_id);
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

int run_headless_smoke_check()
{
    const int sdl_ver = SDL_GetVersion();
    std::printf("Takt headless check: SDL %d.%d.%d, Dear ImGui %s\n", SDL_VERSIONNUM_MAJOR(sdl_ver),
                SDL_VERSIONNUM_MINOR(sdl_ver), SDL_VERSIONNUM_MICRO(sdl_ver), ImGui::GetVersion());

    takt::FontBundle fonts;
    std::string err;
    if (!fonts.load_default(&err))
    {
        std::fprintf(stderr, "Font load failed: %s\n", err.c_str());
        return 1;
    }

    const takt::Score sample = takt::make_sample_piano_nocturne();
    const takt::SheetLayout layout = takt::layout_score(sample, fonts);
    const std::string svg = takt::export_svg_string(layout, fonts);
    const std::string pdf = takt::export_pdf_bytes(layout, fonts);

    ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui::DestroyContext();

    std::printf("Layout OK: %zu page(s), %zu events, SVG %zu bytes, PDF %zu bytes\n", layout.pages.size(),
                layout.events.size(), svg.size(), pdf.size());
    return 0;
}

void capture_renderer_screenshot(SDL_Renderer* renderer, const std::string& path)
{
    SDL_Surface* surface = SDL_RenderReadPixels(renderer, nullptr);
    if (!surface)
    {
        return;
    }
    SDL_Surface* rgba = SDL_ConvertSurface(surface, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(surface);
    if (!rgba)
    {
        return;
    }
    std::string err;
    if (!takt::write_png_rgba(path, static_cast<uint32_t>(rgba->w), static_cast<uint32_t>(rgba->h),
                              static_cast<const uint8_t*>(rgba->pixels), rgba->pitch, &err))
    {
        std::fprintf(stderr, "Screenshot failed: %s\n", err.c_str());
    }
    SDL_DestroySurface(rgba);
}

void record_file_mtime(takt::ui::EditorState& ed, const std::string& path)
{
    std::error_code ec;
    const auto mtime = std::filesystem::last_write_time(path, ec);
    if (!ec)
    {
        ed.last_file_mtime = mtime;
        ed.has_file_mtime = true;
    }
}

bool open_file(takt::ui::EditorState& ed, const std::string& path, std::string* err)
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
    return true;
}

void save_file(takt::ui::EditorState& ed, const std::string& path, double now_sec)
{
    std::string err;
    if (takt::save_takt_source(path, ed.takt_source, &err))
    {
        ed.current_file_path = path;
        record_file_mtime(ed, path);
        ed.set_status("Saved " + path, now_sec);
    }
    else
    {
        ed.set_status("Save failed: " + err, now_sec);
    }
}

// Live reload: picks up saves from Helix or another editor. Returns true when the file was reloaded.
bool reload_if_changed_on_disk(takt::ui::EditorState& ed)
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
    std::ifstream in(ed.current_file_path);
    if (!in)
    {
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    ed.takt_source = ss.str();
    ed.source_text_replaced = true;
    ed.apply_source_edit();
    ed.set_status("Reloaded " + std::filesystem::path(ed.current_file_path).filename().string(), ImGui::GetTime(), 2.5);
    return true;
}

// Applies the results of native file dialogs that finished since the last frame.
void drain_dialog_results(PendingDialogQueue& queue, takt::ui::EditorState& ed)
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
        const int fmt =
            takt::ui::export_format_for_extension(std::filesystem::path(ed.export_path).extension().string());
        if (fmt >= 0)
        {
            ed.export_format_idx = fmt;
        }
    }
}

// Full-window host (below the header bar) for the docked panels.
void draw_dock_host(takt::ui::EditorState& ed, float header_h)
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
void run_deferred_actions(takt::ui::UiActionRequests& actions, takt::ui::EditorState& ed, SDL_Window* window,
                          SDL_Renderer* renderer, PendingDialogQueue& queue, double now_sec)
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
        SDL_ShowOpenFileDialog(on_dialog_result<&PendingDialogQueue::open>, &queue, window, kTaktFilters,
                               SDL_arraysize(kTaktFilters), nullptr, false);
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
        SDL_ShowSaveFileDialog(on_dialog_result<&PendingDialogQueue::save>, &queue, window, kTaktFilters,
                               SDL_arraysize(kTaktFilters), nullptr);
    }
    if (actions.export_browse_dialog)
    {
        SDL_ShowSaveFileDialog(on_dialog_result<&PendingDialogQueue::export_target>, &queue, window, kExportFilters,
                               SDL_arraysize(kExportFilters), nullptr);
    }
}

// True when a window close or quit was requested.
bool is_quit_event(const SDL_Event& event, SDL_Window* window)
{
    return event.type == SDL_EVENT_QUIT ||
           (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == SDL_GetWindowID(window));
}

} // namespace

int main(int argc, char** argv)
{
    const StartupOptions opts = parse_cli_args(argc, argv);
    if (opts.headless)
    {
        return run_headless_smoke_check();
    }

    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_WindowFlags win_flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (!opts.screenshot_path.empty())
    {
        win_flags |= SDL_WINDOW_HIDDEN;
    }
    SDL_Window* window = SDL_CreateWindow("Takt - Sheet Music Editor", 1440, 900, win_flags);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    if (!window || !renderer)
    {
        std::fprintf(stderr, "Failed to create SDL3 window/renderer: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);

    const float display_scale = std::max(1.0f, SDL_GetWindowDisplayScale(window));

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;

    const takt::ui::UiFonts ui_fonts = takt::ui::load_ui_fonts(display_scale);
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    takt::FontBundle music_fonts;
    std::string font_err;
    if (!music_fonts.load_default(&font_err))
    {
        std::fprintf(stderr, "Warning: failed to load default fonts: %s\n", font_err.c_str());
    }

    takt::Synthesizer synth;
    takt::ui::AudioEngine audio;
    if (opts.screenshot_path.empty())
    {
        audio.init(&synth);
    }

    takt::ui::EditorState ed;
    ed.synth = &synth;
    ed.theme = opts.dark ? takt::ui::ThemeMode::Dark : takt::ui::ThemeMode::Light;
    ed.dark_paper = opts.dark_paper || opts.dark; // dark theme starts with dark paper
    ed.mode = opts.mode;
    takt::ui::apply_theme(ed.theme);
    takt::ui::ThemeMode applied_theme = ed.theme;

    std::string open_err;
    if (opts.file_path.empty() || !open_file(ed, opts.file_path, &open_err))
    {
        ed.set_score(takt::make_sample_piano_nocturne());
        if (!opts.file_path.empty())
        {
            ed.set_status("Could not open file: " + open_err, ImGui::GetTime());
        }
    }

    if (opts.playhead_beat >= 0.0)
    {
        synth.load_score(ed.score);
        synth.seek_beat(opts.playhead_beat);
        ed.synth_dirty = false;
    }

    takt::SheetLayout layout;
    takt::ui::PageTextureCache page_cache;
    PendingDialogQueue dialog_queue;
    float last_render_dpi = 0.0f;

    bool running = true;
    int active_frames = 8; // settle initial docking & ImGui hover states
    int screenshot_warmup = opts.screenshot_path.empty() ? -1 : 4;
    bool was_playing = false;

    while (running)
    {
        const bool reloaded_from_disk = reload_if_changed_on_disk(ed);
        if (reloaded_from_disk)
        {
            active_frames = 6;
        }

        const bool need_continuous_render = !opts.screenshot_path.empty() || synth.is_playing() || ed.dragging_note ||
                                            ed.layout_dirty || ed.textures_dirty || dialog_queue.any_pending() ||
                                            reloaded_from_disk || (ImGui::GetTime() < ed.status_msg_until) ||
                                            io.WantTextInput || (active_frames > 0);

        // Event-driven idle sleep: when static, wait up to 200ms and skip redundant redraws (~0% CPU/GPU).
        SDL_Event event;
        if (ed.power_save_idle && !need_continuous_render)
        {
            if (!SDL_WaitEventTimeout(&event, 200))
            {
                continue;
            }
            active_frames = 6;
            ImGui_ImplSDL3_ProcessEvent(&event);
            running = !is_quit_event(event, window);
        }
        while (SDL_PollEvent(&event))
        {
            active_frames = 6;
            ImGui_ImplSDL3_ProcessEvent(&event);
            running = running && !is_quit_event(event, window);
        }
        if (!running)
        {
            break;
        }
        if (active_frames > 0)
        {
            --active_frames;
        }

        drain_dialog_results(dialog_queue, ed);

        // Rebuild layout, playback timeline, and cached page textures only when dirty
        if (ed.layout_dirty)
        {
            layout = takt::layout_score(ed.score, music_fonts, takt::ui::build_layout_options(ed));
            ed.layout_dirty = false;
            ed.textures_dirty = true;
        }
        if (ed.synth_dirty)
        {
            synth.load_score(ed.score);
            ed.synth_dirty = false;
        }
        const float target_dpi = std::clamp(72.0f * ed.zoom * display_scale, 96.0f, 300.0f);
        if (ed.textures_dirty || std::abs(target_dpi - last_render_dpi) > 22.0f)
        {
            page_cache.rebuild(renderer, layout, music_fonts, target_dpi);
            last_render_dpi = target_dpi;
            ed.textures_dirty = false;
        }

        // Theme switches are applied here, between frames, never inside a style push scope.
        if (ed.theme != applied_theme)
        {
            takt::ui::apply_theme(ed.theme);
            applied_theme = ed.theme;
        }

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        const takt::ui::UiPalette pal = takt::ui::get_palette(ed.theme);
        const double now_sec = ImGui::GetTime();
        takt::ui::UiActionRequests actions{};

        takt::ui::handle_global_shortcuts(ed, synth, now_sec, actions);

        constexpr float kHeaderH = 52.0f;
        takt::ui::draw_header_bar(ed, synth, ui_fonts, pal, now_sec, kHeaderH, actions);
        draw_dock_host(ed, kHeaderH);

        if (ed.mode == takt::ui::EditorMode::Visual || ed.mode == takt::ui::EditorMode::Studio)
        {
            takt::ui::draw_palette_panel(ed, ui_fonts, pal);
            takt::ui::draw_inspector_panel(ed, ui_fonts, pal, actions);
        }
        if (ed.mode == takt::ui::EditorMode::SimpleSource || ed.mode == takt::ui::EditorMode::Studio)
        {
            takt::ui::draw_source_panel(ed, ui_fonts, pal);
        }
        takt::ui::draw_sheet_viewport(ed, synth, layout, page_cache, pal);
        takt::ui::draw_export_modal(ed, music_fonts, pal, now_sec, actions);

        run_deferred_actions(actions, ed, window, renderer, dialog_queue, now_sec);

        // Present frame
        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, static_cast<uint8_t>(pal.canvas_bg.x * 255.0f),
                               static_cast<uint8_t>(pal.canvas_bg.y * 255.0f),
                               static_cast<uint8_t>(pal.canvas_bg.z * 255.0f), 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);

        if (screenshot_warmup == 0)
        {
            capture_renderer_screenshot(renderer, opts.screenshot_path);
            running = false;
        }
        else if (screenshot_warmup > 0)
        {
            --screenshot_warmup;
        }

        SDL_RenderPresent(renderer);

        if (was_playing && !synth.is_playing())
        {
            active_frames = std::max(active_frames, 3);
        }
        was_playing = synth.is_playing();
    }

    audio.shutdown();
    page_cache.clear();
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
