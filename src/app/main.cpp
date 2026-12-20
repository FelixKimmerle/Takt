#include "app.hpp"
#include "export.hpp"
#include "font.hpp"
#include "layout.hpp"
#include "score.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace
{

struct StartupOptions
{
    bool headless = false;
    std::string screenshot_path;
    takt::ui::AppOptions app; // file, theme, mode and playhead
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
            opts.app.dark = true;
        }
        else if (std::strcmp(argv[i], "--dark-paper") == 0)
        {
            opts.app.dark_paper = true;
        }
        else if (std::strcmp(argv[i], "--mode") == 0 && i + 1 < argc)
        {
            const char* mode_str = argv[++i];
            if (std::strcmp(mode_str, "simple") == 0)
            {
                opts.app.mode = takt::ui::EditorMode::SimpleSource;
            }
            else if (std::strcmp(mode_str, "studio") == 0)
            {
                opts.app.mode = takt::ui::EditorMode::Studio;
            }
            else
            {
                opts.app.mode = takt::ui::EditorMode::Visual;
            }
        }
        else if (std::strcmp(argv[i], "--ui-scale") == 0 && i + 1 < argc)
        {
            opts.app.ui_scale = std::strtof(argv[++i], nullptr); // 0 (monitor scale) for garbage
        }
        else if (std::strcmp(argv[i], "--playhead") == 0 && i + 1 < argc)
        {
            opts.app.playhead_beat = std::strtod(argv[++i], nullptr); // 0 for garbage, never throws
        }
        else if (argv[i][0] != '-')
        {
            opts.app.file_path = argv[i];
        }
    }
    return opts;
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

// takt.exe is a GUI program, so Windows opens no console window for it. Started from a terminal,
// it writes its messages (--headless, warnings) to that terminal instead.
void attach_parent_console()
{
#ifdef _WIN32
    if (AttachConsole(ATTACH_PARENT_PROCESS))
    {
        std::FILE* f = nullptr;
        freopen_s(&f, "CONOUT$", "w", stdout);
        freopen_s(&f, "CONOUT$", "w", stderr);
    }
#endif
}

} // namespace

int main(int argc, char** argv)
{
    attach_parent_console();
    StartupOptions opts = parse_cli_args(argc, argv);
    if (opts.headless)
    {
        return run_headless_smoke_check();
    }

    const bool screenshot = !opts.screenshot_path.empty();
    opts.app.hidden_window = screenshot;
    opts.app.audio = !screenshot;
    opts.app.never_idle = screenshot;
    if (!screenshot) // screenshots look the same on every machine
    {
        opts.app.settings_path = takt::ui::default_settings_path();
    }

    takt::ui::App app;
    if (!app.init(opts.app))
    {
        return 1;
    }
    if (screenshot)
    {
        // A few frames let docking and fonts settle before the capture.
        app.on_before_present = [&app, &opts, warmup = 4]() mutable
        {
            if (warmup-- == 0)
            {
                capture_renderer_screenshot(app.renderer(), opts.screenshot_path);
                app.request_quit();
            }
        };
    }
    while (app.frame())
    {
    }
    app.shutdown();
    return 0;
}
