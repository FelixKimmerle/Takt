#include "audio_engine.hpp"
#include "code_editor.hpp"
#include "editor_state.hpp"
#include "export.hpp"
#include "font.hpp"
#include "layout.hpp"
#include "score.hpp"
#include "synth.hpp"
#include "takt_format.hpp"
#include "theme.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>
#include <imgui_internal.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace
{

struct PageTexture
{
    SDL_Texture* tex = nullptr;
    uint32_t px_w = 0;
    uint32_t px_h = 0;
    float pt_w = 0.0f;
    float pt_h = 0.0f;
};

struct PendingDialogResult
{
    std::mutex mu;
    bool has_open = false;
    std::string open_path;
    bool has_save = false;
    std::string save_path;
    bool has_export = false;
    std::string export_path;
};

void SDLCALL on_open_dialog(void* userdata, const char* const* filelist, int /*filter*/)
{
    auto* pd = static_cast<PendingDialogResult*>(userdata);
    if (pd && filelist && filelist[0])
    {
        std::lock_guard<std::mutex> lk(pd->mu);
        pd->open_path = filelist[0];
        pd->has_open = true;
    }
}

void SDLCALL on_save_dialog(void* userdata, const char* const* filelist, int /*filter*/)
{
    auto* pd = static_cast<PendingDialogResult*>(userdata);
    if (pd && filelist && filelist[0])
    {
        std::lock_guard<std::mutex> lk(pd->mu);
        pd->save_path = filelist[0];
        pd->has_save = true;
    }
}

void SDLCALL on_export_dialog(void* userdata, const char* const* filelist, int /*filter*/)
{
    auto* pd = static_cast<PendingDialogResult*>(userdata);
    if (pd && filelist && filelist[0])
    {
        std::lock_guard<std::mutex> lk(pd->mu);
        pd->export_path = filelist[0];
        pd->has_export = true;
    }
}

void destroy_page_textures(std::vector<PageTexture>& textures)
{
    for (auto& pt : textures)
    {
        if (pt.tex)
        {
            SDL_DestroyTexture(pt.tex);
        }
    }
    textures.clear();
}

void rebuild_page_textures(SDL_Renderer* renderer, const takt::SheetLayout& layout, const takt::FontBundle& fonts,
                           float render_dpi, std::vector<PageTexture>& textures)
{
    destroy_page_textures(textures);
    textures.reserve(layout.pages.size());
    for (const auto& page : layout.pages)
    {
        takt::ImageRGBA img = takt::rasterize_page(page, fonts, render_dpi, /*transparent_bg=*/false);
        SDL_Texture* tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                                             static_cast<int>(img.width), static_cast<int>(img.height));
        if (tex)
        {
            SDL_UpdateTexture(tex, nullptr, img.pixels.data(), static_cast<int>(img.width * 4u));
            SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
        }
        textures.push_back(PageTexture{tex, img.width, img.height, page.width_pt, page.height_pt});
    }
}

takt::LayoutOptions build_layout_options(const takt::ui::EditorState& st)
{
    takt::LayoutOptions opt;
    opt.paper = st.paper_size;
    if (st.dark_paper)
    {
        opt.paper_bg = {32, 34, 40, 255};
        opt.ink = {236, 239, 245, 255};
        opt.muted = {148, 154, 168, 255};
    }
    else
    {
        opt.paper_bg = {255, 255, 255, 255};
        opt.ink = {24, 24, 28, 255};
        opt.muted = {120, 124, 134, 255};
    }
    return opt;
}

void setup_dock_layout(ImGuiID dockspace_id, takt::ui::EditorMode mode)
{
    ImGui::DockBuilderRemoveNode(dockspace_id);
    ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspace_id, ImGui::GetMainViewport()->WorkSize);

    ImGuiID main_id = dockspace_id;
    if (mode == takt::ui::EditorMode::Visual)
    {
        ImGuiID left_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Left, 0.17f, nullptr, &main_id);
        ImGuiID right_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Right, 0.22f, nullptr, &main_id);
        ImGui::DockBuilderDockWindow("Palette", left_id);
        ImGui::DockBuilderDockWindow("Inspector", right_id);
        ImGui::DockBuilderDockWindow("Sheet", main_id);
    }
    else if (mode == takt::ui::EditorMode::SimpleSource)
    {
        ImGuiID left_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Left, 0.38f, nullptr, &main_id);
        ImGui::DockBuilderDockWindow("Source (.takt)", left_id);
        ImGui::DockBuilderDockWindow("Sheet", main_id);
    }
    else // Studio
    {
        ImGuiID left_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Left, 0.16f, nullptr, &main_id);
        ImGuiID right_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Right, 0.22f, nullptr, &main_id);
        ImGuiID bottom_id = ImGui::DockBuilderSplitNode(main_id, ImGuiDir_Down, 0.28f, nullptr, &main_id);
        ImGui::DockBuilderDockWindow("Palette", left_id);
        ImGui::DockBuilderDockWindow("Inspector", right_id);
        ImGui::DockBuilderDockWindow("Source (.takt)", bottom_id);
        ImGui::DockBuilderDockWindow("Sheet", main_id);
    }

    ImGui::DockBuilderFinish(dockspace_id);
}

int run_headless()
{
    const int v = SDL_GetVersion();
    std::printf("Takt headless check: SDL %d.%d.%d, Dear ImGui %s\n", SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v),
                SDL_VERSIONNUM_MICRO(v), ImGui::GetVersion());

    takt::FontBundle fonts;
    std::string err;
    if (!fonts.load_default(&err))
    {
        std::fprintf(stderr, "Font load failed: %s\n", err.c_str());
        return 1;
    }

    const takt::Score sc = takt::make_sample_piano_nocturne();
    const takt::SheetLayout layout = takt::layout_score(sc, fonts);
    const std::string svg = takt::export_svg_string(layout, fonts);
    const std::string pdf = takt::export_pdf_bytes(layout, fonts);

    ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui::DestroyContext();

    std::printf("Layout OK: %zu page(s), %zu events, SVG %zu bytes, PDF %zu bytes\n", layout.pages.size(),
                layout.events.size(), svg.size(), pdf.size());
    return 0;
}

std::string replace_extension(const std::string& path, const char* new_ext)
{
    std::filesystem::path p(path);
    p.replace_extension(new_ext);
    return p.string();
}

} // namespace

int main(int argc, char** argv)
{
    std::string startup_file;
    std::string screenshot_path;
    bool start_dark = false;
    bool start_dark_paper = false;
    takt::ui::EditorMode start_mode = takt::ui::EditorMode::Visual;
    double start_playhead = -1.0;

    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--headless") == 0)
        {
            return run_headless();
        }
        if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc)
        {
            screenshot_path = argv[++i];
        }
        else if (std::strcmp(argv[i], "--dark") == 0)
        {
            start_dark = true;
        }
        else if (std::strcmp(argv[i], "--dark-paper") == 0)
        {
            start_dark_paper = true;
        }
        else if (std::strcmp(argv[i], "--mode") == 0 && i + 1 < argc)
        {
            const char* m = argv[++i];
            if (std::strcmp(m, "simple") == 0)
            {
                start_mode = takt::ui::EditorMode::SimpleSource;
            }
            else if (std::strcmp(m, "studio") == 0)
            {
                start_mode = takt::ui::EditorMode::Studio;
            }
            else
            {
                start_mode = takt::ui::EditorMode::Visual;
            }
        }
        else if (std::strcmp(argv[i], "--playhead") == 0 && i + 1 < argc)
        {
            start_playhead = std::stod(argv[++i]);
        }
        else if (argv[i][0] != '-')
        {
            startup_file = argv[i];
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_WindowFlags win_flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (!screenshot_path.empty())
    {
        win_flags |= SDL_WINDOW_HIDDEN;
    }
    SDL_Window* window = SDL_CreateWindow("Takt — Sheet Music Editor", 1440, 900, win_flags);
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
    // Keep keyboard shortcuts (Space, Arrows, A-G) dedicated to sheet editing & playback
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr; // Clean deterministic workspace layouts

    takt::ui::UiFonts ui_fonts = takt::ui::load_ui_fonts(display_scale);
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
    if (screenshot_path.empty())
    {
        audio.init(&synth);
    }

    takt::ui::EditorState ed;
    ed.synth = &synth;
    if (start_dark)
    {
        ed.theme = takt::ui::ThemeMode::Dark;
    }
    if (start_dark_paper)
    {
        ed.dark_paper = true;
    }
    ed.mode = start_mode;
    takt::ui::apply_theme(ed.theme);

    auto record_file_mtime = [&](const std::string& path)
    {
        std::error_code ec;
        const auto mt = std::filesystem::last_write_time(path, ec);
        if (!ec)
        {
            ed.last_file_mtime = mt;
            ed.has_file_mtime = true;
        }
    };

    if (!startup_file.empty())
    {
        takt::ParseResult pr;
        std::string io_err;
        if (takt::load_takt_file(startup_file, pr, &io_err))
        {
            ed.set_score(std::move(pr.score));
            ed.current_file_path = startup_file;
            ed.source_errors = pr.errors;
            record_file_mtime(startup_file);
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

    takt::SheetLayout layout;
    std::vector<PageTexture> page_textures;
    float last_render_dpi = 0.0f;
    bool open_export_modal = false;
    bool open_context_menu = false;
    PendingDialogResult pending_dialogs;

    const SDL_DialogFileFilter takt_filters[] = {{"Takt Score (*.takt)", "takt"}, {"All Files", "*"}};
    const SDL_DialogFileFilter export_filters[] = {
        {"PDF Document (*.pdf)", "pdf"}, {"SVG Vector (*.svg)", "svg"},   {"PNG Image (*.png)", "png"},
        {"JPEG Image (*.jpg)", "jpg"},   {"Takt Score (*.takt)", "takt"},
    };

    if (start_playhead >= 0.0)
    {
        synth.load_score(ed.score);
        synth.seek_beat(start_playhead);
        ed.synth_dirty = false;
    }

    bool running = true;
    int active_frames = 8; // render initial frames so docking/layout settle
    int screenshot_warmup = screenshot_path.empty() ? -1 : 4;
    bool was_playing = false;

    while (running)
    {
        bool has_pending_dialog = false;
        {
            std::lock_guard<std::mutex> lk(pending_dialogs.mu);
            has_pending_dialog = pending_dialogs.has_open || pending_dialogs.has_save || pending_dialogs.has_export;
        }

        bool file_changed_on_disk = false;
        if (ed.watch_file && !ed.current_file_path.empty())
        {
            std::error_code ec;
            const auto mt = std::filesystem::last_write_time(ed.current_file_path, ec);
            if (!ec && (!ed.has_file_mtime || mt != ed.last_file_mtime))
            {
                ed.last_file_mtime = mt;
                ed.has_file_mtime = true;
                std::ifstream in(ed.current_file_path);
                if (in)
                {
                    std::ostringstream ss;
                    ss << in.rdbuf();
                    ed.takt_source = ss.str();
                    ed.apply_source_edit();
                    ed.set_status("Reloaded " + std::filesystem::path(ed.current_file_path).filename().string(),
                                  ImGui::GetTime(), 2.5);
                    file_changed_on_disk = true;
                    active_frames = 6;
                }
            }
        }

        const bool need_continuous_render = !screenshot_path.empty() || synth.is_playing() || ed.dragging_note ||
                                            ed.layout_dirty || ed.textures_dirty || has_pending_dialog ||
                                            file_changed_on_disk || (ImGui::GetTime() < ed.status_msg_until) ||
                                            io.WantTextInput || (active_frames > 0);

        SDL_Event event;
        bool got_event = false;
        if (ed.power_save_idle && !need_continuous_render)
        {
            // Sleep until an input/window event arrives (0% CPU/GPU while static/idle)
            if (SDL_WaitEventTimeout(&event, 200))
            {
                got_event = true;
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
                // Still completely idle: keep displaying the previous framebuffer without re-rendering
                continue;
            }
        }

        while (SDL_PollEvent(&event))
        {
            got_event = true;
            active_frames = 6;
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT ||
                (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == SDL_GetWindowID(window)))
            {
                running = false;
            }
        }
        (void)got_event;
        if (!running)
        {
            break;
        }
        if (active_frames > 0)
        {
            --active_frames;
        }

        // Process native file dialog callbacks
        {
            std::lock_guard<std::mutex> lk(pending_dialogs.mu);
            if (pending_dialogs.has_open)
            {
                pending_dialogs.has_open = false;
                takt::ParseResult pr;
                std::string err;
                if (takt::load_takt_file(pending_dialogs.open_path, pr, &err))
                {
                    ed.set_score(std::move(pr.score));
                    ed.current_file_path = pending_dialogs.open_path;
                    ed.source_errors = pr.errors;
                    record_file_mtime(ed.current_file_path);
                    ed.set_status("Opened " + ed.current_file_path, ImGui::GetTime());
                }
                else
                {
                    ed.set_status("Open failed: " + err, ImGui::GetTime());
                }
            }
            if (pending_dialogs.has_save)
            {
                pending_dialogs.has_save = false;
                std::string path = pending_dialogs.save_path;
                if (std::filesystem::path(path).extension().empty())
                {
                    path += ".takt";
                }
                std::string err;
                if (takt::save_takt_file(path, ed.score, &err))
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
            if (pending_dialogs.has_export)
            {
                pending_dialogs.has_export = false;
                ed.export_path = pending_dialogs.export_path;
            }
        }

        // Rebuild layout, synth timeline, and rasterized page textures only when dirty
        if (ed.layout_dirty)
        {
            layout = takt::layout_score(ed.score, music_fonts, build_layout_options(ed));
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
            rebuild_page_textures(renderer, layout, music_fonts, target_dpi, page_textures);
            last_render_dpi = target_dpi;
            ed.textures_dirty = false;
        }

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        const takt::ui::UiPalette pal = takt::ui::get_palette(ed.theme);
        const double now_sec = ImGui::GetTime();

        // Global keyboard shortcuts (when not typing in a text input)
        if (!io.WantTextInput)
        {
            const bool ctrl = io.KeyCtrl;
            const bool shift = io.KeyShift;

            if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Z, false))
            {
                if (shift)
                {
                    if (ed.redo())
                    {
                        ed.set_status("Redo", now_sec, 1.5);
                    }
                }
                else
                {
                    if (ed.undo())
                    {
                        ed.set_status("Undo", now_sec, 1.5);
                    }
                }
            }
            else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Y, false))
            {
                if (ed.redo())
                {
                    ed.set_status("Redo", now_sec, 1.5);
                }
            }
            else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_S, false))
            {
                if (!ed.current_file_path.empty())
                {
                    std::string err;
                    if (takt::save_takt_file(ed.current_file_path, ed.score, &err))
                    {
                        record_file_mtime(ed.current_file_path);
                        ed.set_status("Saved " + ed.current_file_path, now_sec);
                    }
                }
                else
                {
                    SDL_ShowSaveFileDialog(on_save_dialog, &pending_dialogs, window, takt_filters, 2, nullptr);
                }
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_Space, false))
            {
                if (synth.is_playing())
                {
                    synth.pause();
                }
                else
                {
                    synth.play();
                }
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
            {
                ed.navigate_event(-1);
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
            {
                ed.navigate_event(+1);
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
            {
                if (shift)
                {
                    ed.transpose_selected_chromatic(+1);
                }
                else
                {
                    ed.transpose_selected_diatonic(+1);
                }
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
            {
                if (shift)
                {
                    ed.transpose_selected_chromatic(-1);
                }
                else
                {
                    ed.transpose_selected_diatonic(-1);
                }
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false))
            {
                ed.delete_selected();
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_1, false))
            {
                ed.set_selected_duration(takt::DurationBase::Whole);
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_2, false))
            {
                ed.set_selected_duration(takt::DurationBase::Half);
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_3, false))
            {
                if (ctrl)
                {
                    ed.toggle_selected_triplet();
                }
                else
                {
                    ed.set_selected_duration(takt::DurationBase::Quarter);
                }
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_4, false))
            {
                ed.set_selected_duration(takt::DurationBase::Eighth);
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_5, false))
            {
                ed.set_selected_duration(takt::DurationBase::Sixteenth);
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_6, false))
            {
                ed.set_selected_duration(takt::DurationBase::ThirtySecond);
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_Period, false))
            {
                ed.toggle_selected_dot();
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_T, false))
            {
                ed.toggle_selected_tie();
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_R, false))
            {
                const size_t si = ed.sel.valid ? ed.sel.staff_idx : 0;
                const size_t mi = ed.sel.valid ? ed.sel.measure_idx : 0;
                const size_t ins = ed.sel.valid ? (ed.sel.event_idx + 1) : 0;
                ed.insert_event_at(si, mi, ins, takt::Pitch{}, /*is_rest=*/true, /*stack_chord=*/false);
            }
            else if (!ctrl)
            {
                // Quick letter-key note insertion: C, D, E, F, G, A, B
                static constexpr std::pair<ImGuiKey, takt::Step> kNoteKeys[] = {
                    {ImGuiKey_C, takt::Step::C}, {ImGuiKey_D, takt::Step::D}, {ImGuiKey_E, takt::Step::E},
                    {ImGuiKey_F, takt::Step::F}, {ImGuiKey_G, takt::Step::G}, {ImGuiKey_A, takt::Step::A},
                    {ImGuiKey_B, takt::Step::B},
                };
                for (const auto& [k, step] : kNoteKeys)
                {
                    if (ImGui::IsKeyPressed(k, false))
                    {
                        const size_t si = ed.sel.valid ? ed.sel.staff_idx : 0;
                        const size_t mi = ed.sel.valid ? ed.sel.measure_idx : 0;
                        const auto clef = ed.score.effective_clef(si, mi);
                        const auto ks = ed.score.effective_key(si, mi);
                        int oct = (clef == takt::Clef::Bass) ? 3 : 4;
                        if (auto* sn = ed.selected_note())
                        {
                            oct = sn->pitch.octave;
                        }
                        takt::Pitch p{step, oct, ks.default_alter(step), false};
                        const size_t ins = ed.sel.valid ? (ed.sel.event_idx + 1) : 0;
                        ed.insert_event_at(si, mi, ins, p, /*is_rest=*/false, /*stack_chord=*/shift);
                        break;
                    }
                }
            }
        }

        // Top Adwaita / Apple-inspired Header Bar
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        constexpr float kHeaderH = 48.0f;

        ImGui::SetNextWindowPos(vp->Pos);
        ImGui::SetNextWindowSize(ImVec2(vp->Size.x, kHeaderH));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 8.0f));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, pal.surface_bg);

        ImGui::Begin("##HeaderBar", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                         ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_NoBringToFrontOnFocus);

        // File menu button
        if (ImGui::Button("File"))
        {
            ImGui::OpenPopup("##FileMenu");
        }
        if (ImGui::BeginPopup("##FileMenu"))
        {
            if (ImGui::MenuItem("New Blank Score"))
            {
                ed.set_score(takt::make_sample_blank(8));
                ed.current_file_path.clear();
                ed.set_status("Created blank score", now_sec);
            }
            if (ImGui::BeginMenu("Samples"))
            {
                if (ImGui::MenuItem("Nocturne in G (Grand Staff, Chords & Triplets)"))
                {
                    ed.set_score(takt::make_sample_piano_nocturne());
                    ed.current_file_path.clear();
                }
                if (ImGui::MenuItem("Ode to Joy (Beethoven)"))
                {
                    ed.set_score(takt::make_sample_ode_to_joy());
                    ed.current_file_path.clear();
                }
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Open .takt..."))
            {
                SDL_ShowOpenFileDialog(on_open_dialog, &pending_dialogs, window, takt_filters, 2, nullptr, false);
            }
            if (ImGui::MenuItem("Save .takt", "Ctrl+S"))
            {
                if (!ed.current_file_path.empty())
                {
                    std::string err;
                    if (takt::save_takt_file(ed.current_file_path, ed.score, &err))
                    {
                        record_file_mtime(ed.current_file_path);
                        ed.set_status("Saved " + ed.current_file_path, now_sec);
                    }
                }
                else
                {
                    SDL_ShowSaveFileDialog(on_save_dialog, &pending_dialogs, window, takt_filters, 2, nullptr);
                }
            }
            if (ImGui::MenuItem("Save .takt As..."))
            {
                SDL_ShowSaveFileDialog(on_save_dialog, &pending_dialogs, window, takt_filters, 2, nullptr);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Export PDF / SVG / PNG / JPG..."))
            {
                open_export_modal = true;
            }
            ImGui::EndPopup();
        }

        ImGui::SameLine(0, 12);

        // Mode segmented switcher (Visual | Simple .takt | Studio)
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(3.0f, 0.0f));
        if (takt::ui::pill_button("Visual", ed.mode == takt::ui::EditorMode::Visual, pal))
        {
            ed.mode = takt::ui::EditorMode::Visual;
            ed.request_reset_dock = true;
        }
        ImGui::SameLine();
        if (takt::ui::pill_button("Simple (.takt)", ed.mode == takt::ui::EditorMode::SimpleSource, pal))
        {
            ed.mode = takt::ui::EditorMode::SimpleSource;
            ed.request_reset_dock = true;
        }
        ImGui::SameLine();
        if (takt::ui::pill_button("Studio", ed.mode == takt::ui::EditorMode::Studio, pal))
        {
            ed.mode = takt::ui::EditorMode::Studio;
            ed.request_reset_dock = true;
        }
        ImGui::PopStyleVar();

        ImGui::SameLine(0, 18);

        // Playback transport controls
        const bool is_playing = synth.is_playing();
        if (takt::ui::pill_button(is_playing ? "Pause" : "Play", is_playing, pal, ImVec2(66, 0)))
        {
            if (is_playing)
            {
                synth.pause();
            }
            else
            {
                synth.play();
            }
        }
        ImGui::SameLine(0, 4);
        if (ImGui::Button("Stop"))
        {
            synth.stop();
        }
        ImGui::SameLine(0, 10);

        ImGui::SetNextItemWidth(76.0f);
        if (ImGui::DragInt("##TempoHdr", &ed.score.tempo_bpm, 0.5f, 30, 300, "%d BPM"))
        {
            ed.commit_visual_edit();
        }
        ImGui::SameLine(0, 6);

        static const char* const kInstNames[] = {"Piano", "Electric Piano", "Organ", "Plucked", "Harpsichord", "Sine"};
        int inst_idx = static_cast<int>(ed.score.default_instrument);
        ImGui::SetNextItemWidth(114.0f);
        if (ImGui::Combo("##InstHdr", &inst_idx, kInstNames, 6))
        {
            ed.push_undo();
            ed.score.default_instrument = static_cast<takt::InstrumentPreset>(inst_idx);
            for (auto& st : ed.score.staves)
            {
                st.instrument = ed.score.default_instrument;
            }
            ed.commit_visual_edit();
        }
        ImGui::SameLine(0, 6);
        float vol = synth.master_volume();
        ImGui::SetNextItemWidth(84.0f);
        int vol_pct = static_cast<int>(std::lround(vol * 100.0f));
        if (ImGui::SliderInt("##VolHdr", &vol_pct, 0, 120, "Vol %d%%"))
        {
            synth.set_master_volume(static_cast<float>(vol_pct) / 100.0f);
        }

        // Right-aligned controls: status toast, zoom, export, theme toggle
        const float right_group_w = 278.0f;
        if (ImGui::GetWindowWidth() - ImGui::GetCursorPosX() > right_group_w + 16.0f)
        {
            if (now_sec < ed.status_msg_until && !ed.status_msg.empty())
            {
                ImGui::SameLine(0, 14);
                ImGui::TextColored(pal.accent, "%s", ed.status_msg.c_str());
            }
            ImGui::SameLine(ImGui::GetWindowWidth() - right_group_w);
        }
        else
        {
            ImGui::SameLine(0, 12);
        }

        if (ImGui::Button("-##ZoomOut", ImVec2(26, 0)))
        {
            ed.zoom = std::clamp(ed.zoom - 0.15f, 0.5f, 3.0f);
        }
        ImGui::SameLine(0, 3);
        char zoom_lbl[16];
        std::snprintf(zoom_lbl, sizeof(zoom_lbl), "%.0f%%", ed.zoom * 100.0f);
        if (ImGui::Button(zoom_lbl, ImVec2(52, 0)))
        {
            ed.zoom = 1.25f;
        }
        ImGui::SameLine(0, 3);
        if (ImGui::Button("+##ZoomIn", ImVec2(26, 0)))
        {
            ed.zoom = std::clamp(ed.zoom + 0.15f, 0.5f, 3.0f);
        }
        ImGui::SameLine(0, 10);
        if (ImGui::Button("Export"))
        {
            open_export_modal = true;
        }
        ImGui::SameLine(0, 6);
        if (ImGui::Button(ed.theme == takt::ui::ThemeMode::Light ? "Dark" : "Light", ImVec2(56, 0)))
        {
            ed.theme =
                (ed.theme == takt::ui::ThemeMode::Light) ? takt::ui::ThemeMode::Dark : takt::ui::ThemeMode::Light;
            takt::ui::apply_theme(ed.theme);
        }

        // Crisp 1px bottom hairline divider under headerbar
        ImGui::GetWindowDrawList()->AddLine(ImVec2(vp->Pos.x, vp->Pos.y + kHeaderH - 1.0f),
                                            ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + kHeaderH - 1.0f),
                                            ImGui::ColorConvertFloat4ToU32(pal.border));

        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(3);

        // Main DockSpace below HeaderBar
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

        // ==================== 1. LEFT PALETTE PANEL ====================
        if (ed.mode == takt::ui::EditorMode::Visual || ed.mode == takt::ui::EditorMode::Studio)
        {
            ImGui::Begin("Palette");

            ImGui::SeparatorText("Tool");
            const float half_w = (ImGui::GetContentRegionAvail().x - 6.0f) * 0.5f;
            if (takt::ui::pill_button("Select", ed.tool == takt::ui::EditTool::Select, pal, ImVec2(half_w, 0)))
            {
                ed.tool = takt::ui::EditTool::Select;
            }
            ImGui::SameLine(0, 6);
            if (takt::ui::pill_button("Note", ed.tool == takt::ui::EditTool::InsertNote, pal, ImVec2(half_w, 0)))
            {
                ed.tool = takt::ui::EditTool::InsertNote;
            }
            if (takt::ui::pill_button("Chord", ed.tool == takt::ui::EditTool::InsertChord, pal, ImVec2(half_w, 0)))
            {
                ed.tool = takt::ui::EditTool::InsertChord;
            }
            ImGui::SameLine(0, 6);
            if (takt::ui::pill_button("Rest", ed.tool == takt::ui::EditTool::InsertRest, pal, ImVec2(half_w, 0)))
            {
                ed.tool = takt::ui::EditTool::InsertRest;
            }

            ImGui::SeparatorText("Duration");
            const auto* sel_ev = ed.selected_event();
            const takt::Duration active_dur = sel_ev ? sel_ev->duration : ed.input_duration;

            struct DurBtn
            {
                const char* label;
                takt::DurationBase base;
            };
            static constexpr DurBtn kDurBtns[] = {
                {"1/1", takt::DurationBase::Whole},      {"1/2", takt::DurationBase::Half},
                {"1/4", takt::DurationBase::Quarter},    {"1/8", takt::DurationBase::Eighth},
                {"1/16", takt::DurationBase::Sixteenth}, {"1/32", takt::DurationBase::ThirtySecond},
            };
            const float third_w = (ImGui::GetContentRegionAvail().x - 10.0f) / 3.0f;
            for (int i = 0; i < 6; ++i)
            {
                if (i % 3 != 0)
                {
                    ImGui::SameLine(0, 5);
                }
                if (takt::ui::pill_button(kDurBtns[i].label, active_dur.base == kDurBtns[i].base, pal,
                                          ImVec2(third_w, 0)))
                {
                    ed.set_selected_duration(kDurBtns[i].base);
                }
            }
            if (takt::ui::pill_button(active_dur.dots == 2 ? "Dot .." : "Dot .", active_dur.dots > 0, pal,
                                      ImVec2(half_w, 0)))
            {
                ed.toggle_selected_dot();
            }
            ImGui::SameLine(0, 6);
            const bool is_tup = sel_ev && sel_ev->tuplet.active();
            if (takt::ui::pill_button("Triplet 3", is_tup, pal, ImVec2(half_w, 0)))
            {
                ed.toggle_selected_triplet();
            }

            ImGui::SeparatorText("Accidentals");
            const auto* sel_note = ed.selected_note();
            struct AccBtn
            {
                const char* label;
                int alter;
                bool force_nat;
            };
            static constexpr AccBtn kAccBtns[] = {
                {"Auto", 99, false},   {"Nat =", 0, true},  {"Sharp #", 1, false},
                {"Flat b", -1, false}, {"Dbl #", 2, false}, {"Dbl b", -2, false},
            };
            for (int i = 0; i < 6; ++i)
            {
                if (i % 2 != 0)
                {
                    ImGui::SameLine(0, 6);
                }
                bool active = false;
                if (kAccBtns[i].alter == 99)
                {
                    active = (ed.input_accidental == 99 && !sel_note);
                }
                else if (sel_note)
                {
                    active = (sel_note->pitch.alter == kAccBtns[i].alter) &&
                             (!kAccBtns[i].force_nat || sel_note->pitch.force_accidental);
                }
                else
                {
                    active = (ed.input_accidental == kAccBtns[i].alter);
                }
                if (takt::ui::pill_button(kAccBtns[i].label, active, pal, ImVec2(half_w, 0)))
                {
                    ed.input_accidental = kAccBtns[i].alter;
                    if (sel_note && kAccBtns[i].alter != 99)
                    {
                        ed.set_selected_accidental(kAccBtns[i].alter, kAccBtns[i].force_nat);
                    }
                }
            }

            ImGui::SeparatorText("Expression");
            const uint8_t art = sel_ev ? sel_ev->articulations : 0;
            if (takt::ui::pill_button("Tie ~", sel_note && sel_note->tie_start, pal, ImVec2(half_w, 0)))
            {
                ed.toggle_selected_tie();
            }
            ImGui::SameLine(0, 6);
            if (takt::ui::pill_button("Slur ( )", sel_ev && (sel_ev->slur_start || sel_ev->slur_end), pal,
                                      ImVec2(half_w, 0)))
            {
                ed.toggle_selected_slur();
            }
            if (takt::ui::pill_button("Staccato", (art & takt::ArticStaccato) != 0, pal, ImVec2(half_w, 0)))
            {
                ed.toggle_selected_articulation(takt::ArticStaccato);
            }
            ImGui::SameLine(0, 6);
            if (takt::ui::pill_button("Accent", (art & takt::ArticAccent) != 0, pal, ImVec2(half_w, 0)))
            {
                ed.toggle_selected_articulation(takt::ArticAccent);
            }
            if (takt::ui::pill_button("Tenuto", (art & takt::ArticTenuto) != 0, pal, ImVec2(half_w, 0)))
            {
                ed.toggle_selected_articulation(takt::ArticTenuto);
            }
            ImGui::SameLine(0, 6);
            if (takt::ui::pill_button("Fermata", (art & takt::ArticFermata) != 0, pal, ImVec2(half_w, 0)))
            {
                ed.toggle_selected_articulation(takt::ArticFermata);
            }

            ImGui::SeparatorText("Dynamics");
            static constexpr std::pair<const char*, takt::Dynamic> kDyns[] = {
                {"pp", takt::Dynamic::PP}, {"p", takt::Dynamic::P}, {"mp", takt::Dynamic::MP},
                {"mf", takt::Dynamic::MF}, {"f", takt::Dynamic::F}, {"ff", takt::Dynamic::FF},
            };
            for (int i = 0; i < 6; ++i)
            {
                if (i % 3 != 0)
                {
                    ImGui::SameLine(0, 5);
                }
                const bool active = sel_ev && sel_ev->dynamic == kDyns[i].second;
                if (takt::ui::pill_button(kDyns[i].first, active, pal, ImVec2(third_w, 0)))
                {
                    ed.set_selected_dynamic(kDyns[i].second);
                }
            }

            ImGui::SeparatorText("Measures");
            if (ImGui::Button("+ Add Measure", ImVec2(-1, 0)))
            {
                ed.add_measure(true);
            }
            if (ImGui::Button("Delete Measure", ImVec2(-1, 0)))
            {
                ed.delete_selected_measure();
            }

            ImGui::Spacing();
            ImGui::TextWrapped("Tip: Drag notes up/down to change pitch, or use A-G, 1-6, arrows & Space.");

            ImGui::End();
        }

        // ==================== 2. RIGHT INSPECTOR PANEL ====================
        if (ed.mode == takt::ui::EditorMode::Visual || ed.mode == takt::ui::EditorMode::Studio)
        {
            ImGui::Begin("Inspector");

            ImGui::SeparatorText("Score");
            if (ImGui::InputText("Title", &ed.score.title))
            {
                ed.commit_visual_edit();
            }
            if (ImGui::InputText("Subtitle", &ed.score.subtitle))
            {
                ed.commit_visual_edit();
            }
            if (ImGui::InputText("Composer", &ed.score.composer))
            {
                ed.commit_visual_edit();
            }

            // Time Signature fraction
            ImGui::AlignTextToFramePadding();
            ImGui::Text("Time");
            ImGui::SameLine(72);
            ImGui::SetNextItemWidth(54);
            if (ImGui::InputInt("##TSNum", &ed.score.time_sig.num, 0, 0))
            {
                ed.score.time_sig.num = std::clamp(ed.score.time_sig.num, 1, 24);
                ed.commit_visual_edit();
            }
            ImGui::SameLine(0, 4);
            ImGui::Text("/");
            ImGui::SameLine(0, 4);
            static constexpr int kDens[] = {1, 2, 4, 8, 16};
            static const char* const kDenLbls[] = {"1", "2", "4", "8", "16"};
            int den_idx = 2;
            for (int i = 0; i < 5; ++i)
            {
                if (kDens[i] == ed.score.time_sig.den)
                {
                    den_idx = i;
                }
            }
            ImGui::SetNextItemWidth(58);
            if (ImGui::Combo("##TSDen", &den_idx, kDenLbls, 5))
            {
                ed.score.time_sig.den = kDens[den_idx];
                ed.commit_visual_edit();
            }

            // Key Signature selector (all 15 fifths + major/minor)
            static const char* const kMajorKeys[] = {"Cb (7b)", "Gb (6b)", "Db (5b)", "Ab (4b)", "Eb (3b)",
                                                     "Bb (2b)", "F (1b)",  "C (0)",   "G (1#)",  "D (2#)",
                                                     "A (3#)",  "E (4#)",  "B (5#)",  "F# (6#)", "C# (7#)"};
            int k_idx = std::clamp(ed.score.key_sig.fifths + 7, 0, 14);
            if (ImGui::Combo("Key", &k_idx, kMajorKeys, 15))
            {
                ed.push_undo();
                ed.score.key_sig.fifths = k_idx - 7;
                ed.commit_visual_edit();
            }

            int paper_idx = static_cast<int>(ed.paper_size);
            static const char* const kPapers[] = {"A4", "US Letter"};
            if (ImGui::Combo("Paper", &paper_idx, kPapers, 2))
            {
                ed.paper_size = static_cast<takt::PaperSize>(paper_idx);
                ed.layout_dirty = true;
            }
            if (ImGui::Checkbox("Dark Paper Sheet", &ed.dark_paper))
            {
                ed.layout_dirty = true;
            }

            ImGui::SeparatorText("Display");
            if (ImGui::Checkbox("VSync (Display Refresh)", &ed.vsync))
            {
                SDL_SetRenderVSync(renderer, ed.vsync ? 1 : 0);
            }
            ImGui::Checkbox("Power-Save When Idle", &ed.power_save_idle);
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("Pause rendering when idle (no mouse/key activity or playback)");
            }
            ImGui::Checkbox("Live Reload File (Helix)", &ed.watch_file);
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("Automatically reload when the open .takt file is saved externally");
            }

            ImGui::SeparatorText("Staves");
            static const char* const kClefNames[] = {"Treble", "Bass", "Alto", "Tenor"};
            for (size_t si = 0; si < ed.score.staves.size(); ++si)
            {
                ImGui::PushID(static_cast<int>(si));
                auto& st = ed.score.staves[si];
                char hdr[64];
                std::snprintf(hdr, sizeof(hdr), "Staff %zu: %s", si + 1,
                              st.name.empty() ? takt::clef_to_string(st.clef) : st.name.c_str());
                if (ImGui::TreeNodeEx(hdr, ImGuiTreeNodeFlags_DefaultOpen))
                {
                    if (ImGui::InputText("Name", &st.name))
                    {
                        ed.commit_visual_edit();
                    }
                    int cl = static_cast<int>(st.clef);
                    if (ImGui::Combo("Clef", &cl, kClefNames, 4))
                    {
                        ed.push_undo();
                        st.clef = static_cast<takt::Clef>(cl);
                        if (si == 0)
                        {
                            ed.score.default_clef = st.clef;
                        }
                        ed.commit_visual_edit();
                    }
                    int si_inst = static_cast<int>(st.instrument);
                    if (ImGui::Combo("Voice", &si_inst, kInstNames, 6))
                    {
                        ed.push_undo();
                        st.instrument = static_cast<takt::InstrumentPreset>(si_inst);
                        ed.commit_visual_edit();
                    }
                    if (ed.score.staves.size() > 1)
                    {
                        if (ImGui::SmallButton("Remove Staff"))
                        {
                            ed.remove_staff(si);
                            ImGui::TreePop();
                            ImGui::PopID();
                            break;
                        }
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            const float half_w = (ImGui::GetContentRegionAvail().x - 6.0f) * 0.5f;
            if (ImGui::Button("+ Treble", ImVec2(half_w, 0)))
            {
                ed.add_staff(takt::Clef::Treble);
            }
            ImGui::SameLine(0, 6);
            if (ImGui::Button("+ Bass", ImVec2(half_w, 0)))
            {
                ed.add_staff(takt::Clef::Bass);
            }

            ImGui::SeparatorText("Selection");
            if (takt::Event* ev = ed.selected_event())
            {
                ImGui::TextColored(pal.text_muted, "Staff %zu · Measure %zu · Event %zu", ed.sel.staff_idx + 1,
                                   ed.sel.measure_idx + 1, ed.sel.event_idx + 1);
                if (ev->is_rest)
                {
                    ImGui::Text("Rest (%s)", ev->is_whole_measure_rest ? "whole measure" : "timed");
                    if (ImGui::Button("Convert to Note (C4)", ImVec2(-1, 0)))
                    {
                        ed.push_undo();
                        ev->is_rest = false;
                        ev->is_whole_measure_rest = false;
                        const auto clef = ed.score.effective_clef(ed.sel.staff_idx, ed.sel.measure_idx);
                        const auto ks = ed.score.effective_key(ed.sel.staff_idx, ed.sel.measure_idx);
                        takt::Note n;
                        n.pitch = takt::Score::staff_pos_to_pitch(4, clef, ks);
                        ev->notes.push_back(n);
                        ed.commit_visual_edit();
                    }
                }
                else
                {
                    ImGui::Text("Notes in %s:", ev->notes.size() > 1 ? "Chord" : "Event");
                    for (size_t ni = 0; ni < ev->notes.size(); ++ni)
                    {
                        ImGui::PushID(static_cast<int>(ni));
                        const bool is_sel_n = (ni == ed.sel.note_idx);
                        if (takt::ui::pill_button(ev->notes[ni].pitch.to_string().c_str(), is_sel_n, pal,
                                                  ImVec2(72, 0)))
                        {
                            ed.sel.note_idx = ni;
                            ed.preview_pitch(ev->notes[ni].pitch, ed.sel.staff_idx);
                        }
                        if (ev->notes.size() > 1)
                        {
                            ImGui::SameLine();
                            if (ImGui::SmallButton("x"))
                            {
                                ed.sel.note_idx = ni;
                                ed.remove_selected_note_from_chord();
                                ImGui::PopID();
                                break;
                            }
                        }
                        ImGui::PopID();
                    }
                    if (ImGui::Button("+ Stack Third Above", ImVec2(-1, 0)))
                    {
                        if (const auto* sn = ed.selected_note())
                        {
                            const auto ks = ed.score.effective_key(ed.sel.staff_idx, ed.sel.measure_idx);
                            takt::Pitch np = takt::Pitch::from_diatonic(sn->pitch.diatonic_index() + 2);
                            np.alter = ks.default_alter(np.step);
                            ed.add_pitch_to_selected_chord(np);
                        }
                    }
                    if (ImGui::Button("Convert to Rest", ImVec2(-1, 0)))
                    {
                        ed.push_undo();
                        ev->is_rest = true;
                        ev->notes.clear();
                        ed.commit_visual_edit();
                    }
                }

                // Measure barline selector
                auto& m = ed.score.staves[ed.sel.staff_idx].measures[ed.sel.measure_idx];
                static const char* const kBarlines[] = {"Normal |",        "Double ||",     "Final |]",
                                                        "Repeat Start |:", "Repeat End :|", "Repeat Both :|:"};
                int bl = static_cast<int>(m.end_barline);
                if (ImGui::Combo("End Barline", &bl, kBarlines, 6))
                {
                    ed.push_undo();
                    for (auto& st : ed.score.staves)
                    {
                        if (ed.sel.measure_idx < st.measures.size())
                        {
                            st.measures[ed.sel.measure_idx].end_barline = static_cast<takt::Barline>(bl);
                        }
                    }
                    ed.commit_visual_edit();
                }

                if (ImGui::Button("Delete Event", ImVec2(-1, 0)))
                {
                    ed.delete_selected();
                }
            }
            else
            {
                ImGui::TextColored(pal.text_muted, "Click any note or rest on the sheet to inspect and edit.");
            }

            ImGui::End();
        }

        // ==================== 3. SIMPLE / SOURCE (.takt) PANEL ====================
        if (ed.mode == takt::ui::EditorMode::SimpleSource || ed.mode == takt::ui::EditorMode::Studio)
        {
            ImGui::Begin("Source (.takt)");

            // Live parse status pill
            if (ed.source_errors.empty())
            {
                ImGui::TextColored(pal.success, "Valid .takt · %d measure%s · %zu %s", ed.score.measure_count(),
                                   ed.score.measure_count() == 1 ? "" : "s", ed.score.staves.size(),
                                   ed.score.staves.size() == 1 ? "staff" : "staves");
            }
            else
            {
                const auto& e = ed.source_errors.front();
                ImGui::TextColored(pal.danger, "Line %d:%d — %s", e.line, e.col, e.message.c_str());
            }

            const float ref_h = ImGui::CollapsingHeader("Syntax Reference") ? 132.0f : 0.0f;
            if (ref_h > 0.0f)
            {
                ImGui::PushFont(ui_fonts.mono);
                ImGui::TextWrapped("Notes:    C4/4 D#4/8 Bb3/2. F=4/4   (sticky octave & duration)\n"
                                   "Chords:   [C4 E4 G4]/2              Rests: r/4, R (whole bar)\n"
                                   "Triplets: 3{C4/8 D4/8 E4/8}         Ties: C4/2~ C4/4\n"
                                   "Slurs:    (C4/4 D4/4 E4/4)          Artic: ! stacc ^ acc _ ten @ ferm\n"
                                   "Dynamics: \\pp \\p \\mp \\mf \\f \\ff    Changes: @time(3/4) @key(G) @clef(bass)");
                ImGui::PopFont();
            }

            const ImVec2 avail = ImGui::GetContentRegionAvail();
            if (takt::ui::render_takt_code_editor("##TaktSource", ed.takt_source, ed.source_analysis, ui_fonts.mono,
                                                  ed.theme, pal, ImVec2(avail.x, std::max(120.0f, avail.y - 4.0f))))
            {
                ed.apply_source_edit();
            }

            ImGui::End();
        }

        // ==================== 4. MAIN SHEET VIEWPORT ====================
        ImGui::PushStyleColor(ImGuiCol_WindowBg, pal.canvas_bg);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("Sheet", nullptr, ImGuiWindowFlags_HorizontalScrollbar);
        ImGui::PopStyleVar();

        const bool sheet_hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
        if (sheet_hovered && io.KeyCtrl && std::abs(io.MouseWheel) > 0.01f)
        {
            ed.zoom = std::clamp(ed.zoom * (io.MouseWheel > 0.0f ? 1.12f : 0.89f), 0.5f, 3.0f);
        }

        // Middle-mouse drag panning
        if (sheet_hovered && ImGui::IsMouseDragging(ImGuiMouseButton_Middle))
        {
            ImGui::SetScrollX(ImGui::GetScrollX() - io.MouseDelta.x);
            ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
        }

        const float pt_to_ui = ed.zoom; // 1pt = 1*zoom UI pixels (at 100%, A4 is ~595px wide)
        const float canvas_w = ImGui::GetContentRegionAvail().x;
        const float page_gap = 28.0f;
        const float top_pad = 24.0f;

        // Playhead info
        size_t ph_page = 0;
        float ph_x = 0.0f, ph_y0 = 0.0f, ph_y1 = 0.0f;
        const bool show_playhead = (synth.is_playing() || synth.current_beat() > 1e-4) &&
                                   layout.playhead_at_beat(synth.current_beat(), ph_page, ph_x, ph_y0, ph_y1);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 mouse = ImGui::GetMousePos();

        ImGui::Dummy(ImVec2(1.0f, top_pad));

        for (size_t pi = 0; pi < page_textures.size(); ++pi)
        {
            const auto& ptex = page_textures[pi];
            const float disp_w = ptex.pt_w * pt_to_ui;
            const float disp_h = ptex.pt_h * pt_to_ui;
            const float x_pad = std::max(24.0f, (canvas_w - disp_w) * 0.5f);

            ImGui::SetCursorPosX(x_pad);
            const ImVec2 p0 = ImGui::GetCursorScreenPos();
            const ImVec2 p1(p0.x + disp_w, p0.y + disp_h);

            // Soft Apple/Adwaita elevation shadow behind page
            const ImU32 sh_outer = ImGui::ColorConvertFloat4ToU32(
                ImVec4(pal.page_shadow.x, pal.page_shadow.y, pal.page_shadow.z, pal.page_shadow.w * 0.45f));
            const ImU32 sh_inner = ImGui::ColorConvertFloat4ToU32(pal.page_shadow);
            dl->AddRectFilled(ImVec2(p0.x - 2, p0.y + 4), ImVec2(p1.x + 2, p1.y + 10), sh_outer, 7.0f);
            dl->AddRectFilled(ImVec2(p0.x, p0.y + 2), ImVec2(p1.x, p1.y + 5), sh_inner, 5.0f);

            if (ptex.tex)
            {
                ImGui::Image(reinterpret_cast<ImTextureID>(ptex.tex), ImVec2(disp_w, disp_h));
            }
            else
            {
                ImGui::Dummy(ImVec2(disp_w, disp_h));
            }

            // Crisp hairline frame around page
            dl->AddRect(p0, p1, ImGui::ColorConvertFloat4ToU32(pal.border), 3.0f);

            const bool page_hovered = ImGui::IsItemHovered();
            const float mx_pt = (mouse.x - p0.x) / pt_to_ui;
            const float my_pt = (mouse.y - p0.y) / pt_to_ui;

            // Highlight selected event/note
            if (ed.sel.valid)
            {
                for (const auto& eh : layout.events)
                {
                    if (eh.page_idx == pi && eh.staff_idx == ed.sel.staff_idx && eh.measure_idx == ed.sel.measure_idx &&
                        eh.event_idx == ed.sel.event_idx)
                    {
                        const ImVec2 r0(p0.x + (eh.x0 - 2.0f) * pt_to_ui, p0.y + (eh.y0 - 2.0f) * pt_to_ui);
                        const ImVec2 r1(p0.x + (eh.x1 + 2.0f) * pt_to_ui, p0.y + (eh.y1 + 2.0f) * pt_to_ui);
                        dl->AddRectFilled(r0, r1, ImGui::ColorConvertFloat4ToU32(pal.accent_soft), 4.0f);
                        dl->AddRect(r0, r1, ImGui::ColorConvertFloat4ToU32(pal.accent), 4.0f, 0, 1.5f);

                        if (ed.sel.note_idx < eh.notes.size())
                        {
                            const auto& nh = eh.notes[ed.sel.note_idx];
                            dl->AddCircle(ImVec2(p0.x + nh.cx * pt_to_ui, p0.y + nh.cy * pt_to_ui),
                                          std::max(nh.radius_x, nh.radius_y) * pt_to_ui * 1.25f,
                                          ImGui::ColorConvertFloat4ToU32(pal.accent), 20, 2.0f);
                        }
                        break;
                    }
                }
            }

            // Highlight actively playing notes across all staves & draw playhead cursor
            const double cur_beat = synth.current_beat();
            if (show_playhead && ph_page == pi)
            {
                for (const auto& eh : layout.events)
                {
                    if (eh.page_idx == pi && !eh.is_rest && cur_beat >= eh.beat_start - 1e-4 &&
                        cur_beat < eh.beat_end - 1e-4)
                    {
                        const ImU32 glow_fill =
                            ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.28f));
                        const ImU32 glow_ring = ImGui::ColorConvertFloat4ToU32(pal.accent);
                        for (const auto& nh : eh.notes)
                        {
                            const ImVec2 nc(p0.x + nh.cx * pt_to_ui, p0.y + nh.cy * pt_to_ui);
                            const float r = std::max(nh.radius_x, nh.radius_y) * pt_to_ui * 1.45f;
                            dl->AddCircleFilled(nc, r, glow_fill, 20);
                            dl->AddCircle(nc, r, glow_ring, 20, 1.8f);
                        }
                    }
                }

                const float sx = p0.x + ph_x * pt_to_ui;
                const float sy0 = p0.y + ph_y0 * pt_to_ui;
                const float sy1 = p0.y + ph_y1 * pt_to_ui;
                dl->AddLine(ImVec2(sx, sy0), ImVec2(sx, sy1), ImGui::ColorConvertFloat4ToU32(pal.accent), 2.4f);
                dl->AddCircleFilled(ImVec2(sx, sy0), 4.5f, ImGui::ColorConvertFloat4ToU32(pal.accent));

                // Smoothly keep active system in view while playing
                if (synth.is_playing())
                {
                    const float win_top = ImGui::GetWindowPos().y + 30.0f;
                    const float win_bot = ImGui::GetWindowPos().y + ImGui::GetWindowHeight() - 30.0f;
                    if (sy0 < win_top || sy1 > win_bot)
                    {
                        const float target_scroll = ImGui::GetScrollY() + (sy0 - win_top) - 40.0f;
                        ImGui::SetScrollY(std::max(0.0f, target_scroll));
                    }
                }
            }

            // Mouse interaction on this page
            if (page_hovered || ed.dragging_note)
            {
                // Find hovered measure
                const takt::MeasureHit* hov_m = nullptr;
                for (const auto& mh : layout.measures)
                {
                    if (mh.page_idx != pi)
                    {
                        continue;
                    }
                    if (mx_pt >= mh.x0 && mx_pt <= mh.x1 && my_pt >= mh.y_top - 4.0f * mh.sp &&
                        my_pt <= mh.y_bottom + 4.0f * mh.sp)
                    {
                        hov_m = &mh;
                        break;
                    }
                }

                // Find hovered event/note
                const takt::EventHit* hov_ev = nullptr;
                size_t hov_note_idx = 0;
                float best_dist = 1e9f;
                for (const auto& eh : layout.events)
                {
                    if (eh.page_idx != pi)
                    {
                        continue;
                    }
                    if (mx_pt >= eh.x0 - 4.0f && mx_pt <= eh.x1 + 4.0f && my_pt >= eh.y0 - 4.0f &&
                        my_pt <= eh.y1 + 4.0f)
                    {
                        if (!eh.notes.empty())
                        {
                            for (const auto& nh : eh.notes)
                            {
                                const float d = std::hypot(mx_pt - nh.cx, my_pt - nh.cy);
                                if (d < best_dist)
                                {
                                    best_dist = d;
                                    hov_ev = &eh;
                                    hov_note_idx = nh.note_idx;
                                }
                            }
                        }
                        else
                        {
                            const float d = std::hypot(mx_pt - eh.x_center, my_pt - 0.5f * (eh.y0 + eh.y1));
                            if (d < best_dist)
                            {
                                best_dist = d;
                                hov_ev = &eh;
                                hov_note_idx = 0;
                            }
                        }
                    }
                }

                // Handle active vertical pitch drag!
                if (ed.dragging_note)
                {
                    if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
                    {
                        // Find measure box of selected event to snap staff position cleanly
                        for (const auto& mh : layout.measures)
                        {
                            if (mh.page_idx == pi && mh.staff_idx == ed.sel.staff_idx &&
                                mh.measure_idx == ed.sel.measure_idx)
                            {
                                const int staff_pos = std::clamp(
                                    static_cast<int>(std::lround((mh.y_bottom - my_pt) / (0.5f * mh.sp))), -10, 18);
                                if (staff_pos != ed.drag_last_staff_pos)
                                {
                                    ed.set_selected_staff_pos(staff_pos, !ed.drag_snapshot_taken);
                                    ed.drag_snapshot_taken = true;
                                    ed.drag_last_staff_pos = staff_pos;
                                }
                                if (const auto* sn = ed.selected_note())
                                {
                                    ImGui::SetTooltip("%s", sn->pitch.to_string().c_str());
                                }
                                break;
                            }
                        }
                    }
                    else
                    {
                        ed.dragging_note = false;
                        ed.drag_snapshot_taken = false;
                    }
                }
                else if (page_hovered)
                {
                    const bool insert_mode =
                        (ed.tool == takt::ui::EditTool::InsertNote || ed.tool == takt::ui::EditTool::InsertChord ||
                         ed.tool == takt::ui::EditTool::InsertRest || io.KeyShift);

                    // Draw subtle ghost preview when inserting notes/chords
                    if (hov_m && insert_mode && ed.tool != takt::ui::EditTool::InsertRest)
                    {
                        const int staff_pos = std::clamp(
                            static_cast<int>(std::lround((hov_m->y_bottom - my_pt) / (0.5f * hov_m->sp))), -8, 16);
                        const float gy_pt = hov_m->y_bottom - static_cast<float>(staff_pos) * (0.5f * hov_m->sp);
                        const float gx_pt =
                            (ed.tool == takt::ui::EditTool::InsertChord && hov_ev) ? hov_ev->x_center : mx_pt;
                        const ImVec2 gc(p0.x + gx_pt * pt_to_ui, p0.y + gy_pt * pt_to_ui);
                        const ImU32 ghost_col =
                            ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.55f));
                        dl->AddEllipseFilled(gc, ImVec2(hov_m->sp * 0.65f * pt_to_ui, hov_m->sp * 0.45f * pt_to_ui),
                                             ghost_col, -0.35f);
                        // Ghost ledger lines
                        for (int p = -2; p >= staff_pos; p -= 2)
                        {
                            const float ly = p0.y + (hov_m->y_bottom - p * 0.5f * hov_m->sp) * pt_to_ui;
                            dl->AddLine(ImVec2(gc.x - hov_m->sp * pt_to_ui, ly),
                                        ImVec2(gc.x + hov_m->sp * pt_to_ui, ly), ghost_col, 1.4f);
                        }
                        for (int p = 10; p <= staff_pos; p += 2)
                        {
                            const float ly = p0.y + (hov_m->y_bottom - p * 0.5f * hov_m->sp) * pt_to_ui;
                            dl->AddLine(ImVec2(gc.x - hov_m->sp * pt_to_ui, ly),
                                        ImVec2(gc.x + hov_m->sp * pt_to_ui, ly), ghost_col, 1.4f);
                        }
                        const auto gp = takt::Score::staff_pos_to_pitch(staff_pos, hov_m->clef, hov_m->key);
                        ImGui::SetTooltip("%s (%s)", gp.to_string().c_str(),
                                          ed.tool == takt::ui::EditTool::InsertChord ? "Add to chord" : "Click to add");
                    }
                    else if (hov_ev)
                    {
                        // Subtle hover highlight on existing event
                        const ImVec2 r0(p0.x + hov_ev->x0 * pt_to_ui, p0.y + hov_ev->y0 * pt_to_ui);
                        const ImVec2 r1(p0.x + hov_ev->x1 * pt_to_ui, p0.y + hov_ev->y1 * pt_to_ui);
                        dl->AddRect(
                            r0, r1,
                            ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.45f)),
                            4.0f);
                    }

                    // Left click: select/drag or insert
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                    {
                        if (!insert_mode && hov_ev)
                        {
                            ed.sel = {true, hov_ev->staff_idx, hov_ev->measure_idx, hov_ev->event_idx, hov_note_idx};
                            if (auto* sn = ed.selected_note())
                            {
                                ed.preview_pitch(sn->pitch, ed.sel.staff_idx);
                                ed.dragging_note = true;
                                ed.drag_snapshot_taken = false;
                                ed.drag_last_staff_pos = takt::Score::pitch_to_staff_pos(
                                    sn->pitch, ed.score.effective_clef(ed.sel.staff_idx, ed.sel.measure_idx));
                            }
                            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                            {
                                synth.seek_beat(hov_ev->beat_start);
                            }
                        }
                        else if (hov_m && (insert_mode || ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)))
                        {
                            const int staff_pos = std::clamp(
                                static_cast<int>(std::lround((hov_m->y_bottom - my_pt) / (0.5f * hov_m->sp))), -8, 16);
                            const auto pitch = takt::Score::staff_pos_to_pitch(staff_pos, hov_m->clef, hov_m->key);

                            // Determine insertion index by X relative to existing events in this measure
                            size_t ins_idx = 0;
                            if (ed.tool == takt::ui::EditTool::InsertChord && hov_ev &&
                                hov_ev->measure_idx == hov_m->measure_idx && hov_ev->staff_idx == hov_m->staff_idx)
                            {
                                ed.insert_event_at(hov_m->staff_idx, hov_m->measure_idx, hov_ev->event_idx, pitch,
                                                   false, /*stack_chord=*/true);
                            }
                            else
                            {
                                for (const auto& eh : layout.events)
                                {
                                    if (eh.staff_idx == hov_m->staff_idx && eh.measure_idx == hov_m->measure_idx &&
                                        eh.x_center < mx_pt)
                                    {
                                        ins_idx = eh.event_idx + 1;
                                    }
                                }
                                ed.insert_event_at(hov_m->staff_idx, hov_m->measure_idx, ins_idx, pitch,
                                                   ed.tool == takt::ui::EditTool::InsertRest, /*stack_chord=*/false);
                            }
                        }
                        else if (hov_m)
                        {
                            // Clicking empty space in measure seeks playback there
                            synth.seek_beat(hov_m->beat_start);
                        }
                    }

                    // Right click: select & open context menu
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                    {
                        if (hov_ev)
                        {
                            ed.sel = {true, hov_ev->staff_idx, hov_ev->measure_idx, hov_ev->event_idx, hov_note_idx};
                        }
                        else if (hov_m)
                        {
                            ed.sel = {true, hov_m->staff_idx, hov_m->measure_idx, 0, 0};
                            ed.clamp_selection();
                        }
                        open_context_menu = true;
                    }
                }
            }

            ImGui::Dummy(ImVec2(1.0f, page_gap));
        }

        if (open_context_menu)
        {
            ImGui::OpenPopup("##SheetContext");
            open_context_menu = false;
        }
        if (ImGui::BeginPopup("##SheetContext"))
        {
            if (ed.selected_note())
            {
                if (ImGui::MenuItem("Sharp (#)"))
                {
                    ed.set_selected_accidental(+1);
                }
                if (ImGui::MenuItem("Flat (b)"))
                {
                    ed.set_selected_accidental(-1);
                }
                if (ImGui::MenuItem("Natural (=)"))
                {
                    ed.set_selected_accidental(0, true);
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Toggle Tie (~)"))
                {
                    ed.toggle_selected_tie();
                }
                if (ImGui::MenuItem("Toggle Slur"))
                {
                    ed.toggle_selected_slur();
                }
                if (ImGui::MenuItem("Stack Third Above"))
                {
                    const auto* sn = ed.selected_note();
                    const auto ks = ed.score.effective_key(ed.sel.staff_idx, ed.sel.measure_idx);
                    takt::Pitch np = takt::Pitch::from_diatonic(sn->pitch.diatonic_index() + 2);
                    np.alter = ks.default_alter(np.step);
                    ed.add_pitch_to_selected_chord(np);
                }
                ImGui::Separator();
            }
            if (ed.selected_event())
            {
                if (ImGui::MenuItem("Toggle Dot (.)"))
                {
                    ed.toggle_selected_dot();
                }
                if (ImGui::MenuItem("Toggle Triplet (3)"))
                {
                    ed.toggle_selected_triplet();
                }
                if (ImGui::MenuItem("Delete Event"))
                {
                    ed.delete_selected();
                }
                ImGui::Separator();
            }
            if (ImGui::MenuItem("Add Measure After"))
            {
                ed.add_measure(true);
            }
            if (ImGui::MenuItem("Delete Measure"))
            {
                ed.delete_selected_measure();
            }
            ImGui::EndPopup();
        }

        ImGui::End();
        ImGui::PopStyleColor();

        // ==================== 5. EXPORT MODAL ====================
        if (open_export_modal)
        {
            ImGui::OpenPopup("Export Sheet");
            open_export_modal = false;
        }
        ImGui::SetNextWindowSize(ImVec2(460, 0), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("Export Sheet", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            static const char* const kFmtLabels[] = {"PDF", "SVG", "PNG", "JPG", ".takt"};
            static const char* const kFmtExts[] = {".pdf", ".svg", ".png", ".jpg", ".takt"};

            ImGui::Text("Format");
            for (int i = 0; i < 5; ++i)
            {
                if (i > 0)
                {
                    ImGui::SameLine(0, 5);
                }
                if (takt::ui::pill_button(kFmtLabels[i], ed.export_format_idx == i, pal, ImVec2(78, 0)))
                {
                    ed.export_format_idx = i;
                    ed.export_path = replace_extension(ed.export_path, kFmtExts[i]);
                }
            }

            ImGui::Spacing();
            ImGui::SetNextItemWidth(320.0f);
            ImGui::InputText("File", &ed.export_path);
            ImGui::SameLine();
            if (ImGui::Button("Browse..."))
            {
                SDL_ShowSaveFileDialog(on_export_dialog, &pending_dialogs, window, export_filters, 5, nullptr);
            }

            if (ed.export_format_idx == 2 || ed.export_format_idx == 3)
            {
                ImGui::SliderFloat("DPI", &ed.export_dpi, 96.0f, 360.0f, "%.0f DPI");
            }
            if (ed.export_format_idx == 3)
            {
                ImGui::SliderInt("JPG Quality", &ed.export_jpg_quality, 50, 100);
            }
            if (ed.export_format_idx == 1 || ed.export_format_idx == 2)
            {
                ImGui::Checkbox("Transparent Background", &ed.export_transparent);
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            if (takt::ui::pill_button("Export", true, pal, ImVec2(120, 0)))
            {
                std::string err;
                bool ok = false;
                const takt::SheetLayout exp_layout =
                    takt::layout_score(ed.score, music_fonts, build_layout_options(ed));
                switch (ed.export_format_idx)
                {
                case 0:
                    ok = takt::export_pdf(ed.export_path, exp_layout, music_fonts, &err);
                    break;
                case 1:
                    ok = takt::export_svg(ed.export_path, exp_layout, music_fonts, -1, ed.export_transparent, &err);
                    break;
                case 2:
                    ok = takt::export_png(ed.export_path, exp_layout, music_fonts, ed.export_dpi, ed.export_transparent,
                                          -1, &err);
                    break;
                case 3:
                    ok = takt::export_jpg(ed.export_path, exp_layout, music_fonts, ed.export_dpi, ed.export_jpg_quality,
                                          -1, &err);
                    break;
                case 4:
                    ok = takt::save_takt_file(ed.export_path, ed.score, &err);
                    break;
                default:
                    break;
                }
                if (ok)
                {
                    ed.set_status("Exported " + ed.export_path, now_sec, 4.5);
                    ImGui::CloseCurrentPopup();
                }
                else
                {
                    ed.set_status("Export error: " + err, now_sec, 5.0);
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(96, 0)))
            {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // Render frame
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
                SDL_Surface* surf = SDL_RenderReadPixels(renderer, nullptr);
                if (surf)
                {
                    SDL_Surface* rgba = SDL_ConvertSurface(surf, SDL_PIXELFORMAT_RGBA32);
                    SDL_DestroySurface(surf);
                    if (rgba)
                    {
                        std::string err;
                        if (!takt::write_png_rgba(screenshot_path, static_cast<uint32_t>(rgba->w),
                                                  static_cast<uint32_t>(rgba->h),
                                                  static_cast<const uint8_t*>(rgba->pixels), rgba->pitch, &err))
                        {
                            std::fprintf(stderr, "Screenshot failed: %s\n", err.c_str());
                        }
                        SDL_DestroySurface(rgba);
                    }
                }
                running = false;
            }
            else
            {
                --screenshot_warmup;
            }
        }

        SDL_RenderPresent(renderer);

        // Keep one extra frame after playback stops so playhead/button updates cleanly
        if (was_playing && !synth.is_playing())
        {
            active_frames = std::max(active_frames, 3);
        }
        was_playing = synth.is_playing();
    }

    audio.shutdown();
    destroy_page_textures(page_textures);
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
