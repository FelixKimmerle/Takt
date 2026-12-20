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

// Native OS file dialog callbacks execute on a background thread; results are queued safely.
struct PendingDialogQueue
{
    std::mutex mu;
    bool has_open = false;
    std::string open_path;
    bool has_save = false;
    std::string save_path;
    bool has_export = false;
    std::string export_path;

    bool any_pending()
    {
        std::lock_guard<std::mutex> lk(mu);
        return has_open || has_save || has_export;
    }
};

void SDLCALL on_open_dialog(void* userdata, const char* const* filelist, int /*filter*/)
{
    auto* q = static_cast<PendingDialogQueue*>(userdata);
    if (q && filelist && filelist[0])
    {
        std::lock_guard<std::mutex> lk(q->mu);
        q->open_path = filelist[0];
        q->has_open = true;
    }
}

void SDLCALL on_save_dialog(void* userdata, const char* const* filelist, int /*filter*/)
{
    auto* q = static_cast<PendingDialogQueue*>(userdata);
    if (q && filelist && filelist[0])
    {
        std::lock_guard<std::mutex> lk(q->mu);
        q->save_path = filelist[0];
        q->has_save = true;
    }
}

void SDLCALL on_export_dialog(void* userdata, const char* const* filelist, int /*filter*/)
{
    auto* q = static_cast<PendingDialogQueue*>(userdata);
    if (q && filelist && filelist[0])
    {
        std::lock_guard<std::mutex> lk(q->mu);
        q->export_path = filelist[0];
        q->has_export = true;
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
    // Keep Space and arrow keys dedicated to playback & sheet navigation rather than ImGui widget focus.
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
    ed.dark_paper = opts.dark_paper;
    ed.mode = opts.mode;
    takt::ui::apply_theme(ed.theme);

    auto record_file_mtime = [&](const std::string& path)
    {
        std::error_code ec;
        const auto mtime = std::filesystem::last_write_time(path, ec);
        if (!ec)
        {
            ed.last_file_mtime = mtime;
            ed.has_file_mtime = true;
        }
    };

    if (!opts.file_path.empty())
    {
        takt::ParseResult parsed;
        std::string io_err;
        std::string file_text;
        if (takt::load_takt_file(opts.file_path, parsed, &io_err, &file_text))
        {
            ed.open_source(std::move(file_text), std::move(parsed));
            ed.current_file_path = opts.file_path;
            record_file_mtime(opts.file_path);
        }
        else
        {
            ed.set_score(takt::make_sample_piano_nocturne());
            ed.set_status("Could not open file: " + io_err, ImGui::GetTime());
        }
    }
    else
    {
        ed.set_score(takt::make_sample_piano_nocturne());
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

    const SDL_DialogFileFilter takt_filters[] = {{"Takt Score (*.takt)", "takt"}, {"All Files", "*"}};
    const SDL_DialogFileFilter export_filters[] = {
        {"PDF Document (*.pdf)", "pdf"}, {"SVG Vector (*.svg)", "svg"}, {"PNG Image (*.png)", "png"},
        {"JPEG Image (*.jpg)", "jpg"},   {"MP3 Audio (*.mp3)", "mp3"},  {"Takt Score (*.takt)", "takt"},
    };

    bool running = true;
    int active_frames = 8; // settle initial docking & ImGui hover states
    int screenshot_warmup = opts.screenshot_path.empty() ? -1 : 4;
    bool was_playing = false;

    while (running)
    {
        // External file watch (live reload on save in Helix or another editor)
        bool reloaded_from_disk = false;
        if (ed.watch_file && !ed.current_file_path.empty())
        {
            std::error_code ec;
            const auto mtime = std::filesystem::last_write_time(ed.current_file_path, ec);
            if (!ec && (!ed.has_file_mtime || mtime != ed.last_file_mtime))
            {
                ed.last_file_mtime = mtime;
                ed.has_file_mtime = true;
                std::ifstream in(ed.current_file_path);
                if (in)
                {
                    std::ostringstream ss;
                    ss << in.rdbuf();
                    ed.takt_source = ss.str();
                    ed.source_text_replaced = true;
                    ed.apply_source_edit();
                    ed.set_status("Reloaded " + std::filesystem::path(ed.current_file_path).filename().string(),
                                  ImGui::GetTime(), 2.5);
                    reloaded_from_disk = true;
                    active_frames = 6;
                }
            }
        }

        const bool need_continuous_render = !opts.screenshot_path.empty() || synth.is_playing() || ed.dragging_note ||
                                            ed.layout_dirty || ed.textures_dirty || dialog_queue.any_pending() ||
                                            reloaded_from_disk || (ImGui::GetTime() < ed.status_msg_until) ||
                                            io.WantTextInput || (active_frames > 0);

        // Event-driven idle sleep: when static, wait up to 200ms and skip redundant redraws (~0% CPU/GPU).
        SDL_Event event;
        if (ed.power_save_idle && !need_continuous_render)
        {
            if (SDL_WaitEventTimeout(&event, 200))
            {
                active_frames = 6;
                ImGui_ImplSDL3_ProcessEvent(&event);
                if (event.type == SDL_EVENT_QUIT || (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                                                     event.window.windowID == SDL_GetWindowID(window)))
                {
                    running = false;
                }
            }
            else
            {
                continue;
            }
        }

        while (SDL_PollEvent(&event))
        {
            active_frames = 6;
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT ||
                (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == SDL_GetWindowID(window)))
            {
                running = false;
            }
        }
        if (!running)
        {
            break;
        }
        if (active_frames > 0)
        {
            --active_frames;
        }

        // Drain native file-dialog results
        {
            std::lock_guard<std::mutex> lk(dialog_queue.mu);
            if (dialog_queue.has_open)
            {
                dialog_queue.has_open = false;
                takt::ParseResult parsed;
                std::string err;
                std::string file_text;
                if (takt::load_takt_file(dialog_queue.open_path, parsed, &err, &file_text))
                {
                    ed.open_source(std::move(file_text), std::move(parsed));
                    ed.current_file_path = dialog_queue.open_path;
                    record_file_mtime(ed.current_file_path);
                    ed.set_status("Opened " + ed.current_file_path, ImGui::GetTime());
                }
                else
                {
                    ed.set_status("Open failed: " + err, ImGui::GetTime());
                }
            }
            if (dialog_queue.has_save)
            {
                dialog_queue.has_save = false;
                std::string path = dialog_queue.save_path;
                if (std::filesystem::path(path).extension().empty())
                {
                    path += ".takt";
                }
                std::string err;
                if (takt::save_takt_source(path, ed.takt_source, &err))
                {
                    ed.current_file_path = path;
                    record_file_mtime(ed.current_file_path);
                    ed.set_status("Saved " + path, ImGui::GetTime());
                }
                else
                {
                    ed.set_status("Save failed: " + err, ImGui::GetTime());
                }
            }
            if (dialog_queue.has_export)
            {
                dialog_queue.has_export = false;
                ed.export_path = dialog_queue.export_path;
                const std::string ext = std::filesystem::path(ed.export_path).extension().string();
                if (ext == ".pdf")
                {
                    ed.export_format_idx = 0;
                }
                else if (ext == ".svg")
                {
                    ed.export_format_idx = 1;
                }
                else if (ext == ".png")
                {
                    ed.export_format_idx = 2;
                }
                else if (ext == ".jpg" || ext == ".jpeg")
                {
                    ed.export_format_idx = 3;
                }
                else if (ext == ".mp3")
                {
                    ed.export_format_idx = 4;
                }
                else if (ext == ".takt")
                {
                    ed.export_format_idx = 5;
                }
            }
        }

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

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        const takt::ui::UiPalette pal = takt::ui::get_palette(ed.theme);
        const double now_sec = ImGui::GetTime();
        takt::ui::UiActionRequests actions{};

        takt::ui::handle_global_shortcuts(ed, synth, now_sec, actions);

        constexpr float kHeaderH = 52.0f;
        takt::ui::draw_header_bar(ed, synth, ui_fonts, pal, now_sec, kHeaderH, actions);

        // Main dockspace host below headerbar
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(vp->Pos.x, vp->Pos.y + kHeaderH));
        ImGui::SetNextWindowSize(ImVec2(vp->Size.x, vp->Size.y - kHeaderH));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("##DockHost", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                         ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
                         ImGuiWindowFlags_NoDocking);
        ImGui::PopStyleVar(3);

        const ImGuiID dockspace_id = ImGui::GetID("TaktDockSpace");
        if (ed.request_reset_dock)
        {
            setup_dock_layout(dockspace_id, ed.mode);
            ed.request_reset_dock = false;
        }
        ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);
        ImGui::End();

        // Docked panels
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

        // Execute deferred shell actions (file dialogs, quick save, VSync)
        if (actions.vsync_changed)
        {
            SDL_SetRenderVSync(renderer, ed.vsync ? 1 : 0);
        }
        if (actions.open_file_dialog)
        {
            SDL_ShowOpenFileDialog(on_open_dialog, &dialog_queue, window, takt_filters, 2, nullptr, false);
        }
        if (actions.save_file_quick)
        {
            if (!ed.current_file_path.empty())
            {
                std::string err;
                if (takt::save_takt_source(ed.current_file_path, ed.takt_source, &err))
                {
                    record_file_mtime(ed.current_file_path);
                    ed.set_status("Saved " + ed.current_file_path, now_sec);
                }
            }
            else
            {
                actions.save_file_as_dialog = true;
            }
        }
        if (actions.save_file_as_dialog)
        {
            SDL_ShowSaveFileDialog(on_save_dialog, &dialog_queue, window, takt_filters, 2, nullptr);
        }
        if (actions.export_browse_dialog)
        {
            SDL_ShowSaveFileDialog(on_export_dialog, &dialog_queue, window, export_filters, 6, nullptr);
        }

        // Present frame
        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, static_cast<uint8_t>(pal.canvas_bg.x * 255.0f),
                               static_cast<uint8_t>(pal.canvas_bg.y * 255.0f),
                               static_cast<uint8_t>(pal.canvas_bg.z * 255.0f), 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);

        if (screenshot_warmup >= 0)
        {
            if (screenshot_warmup == 0)
            {
                capture_renderer_screenshot(renderer, opts.screenshot_path);
                running = false;
            }
            else
            {
                --screenshot_warmup;
            }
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
