#pragma once

#include "nobcpp.hpp"

#include <memory>
#include <string>
#include <vector>

struct TaktTargets
{
    std::shared_ptr<nob::Target> core;
    std::shared_ptr<nob::Target> imgui;    // null when built with --no-gui
    std::shared_ptr<nob::Target> imgui_te; // Dear ImGui + Test Engine, null unless --gui-tests
    std::shared_ptr<nob::Target> grammar;  // Tree-sitter shared library (takt.so / takt.dylib / takt.dll)
    // Window icon PNGs as generated .inc files (in `generated_dir`), for the editor; null with --no-gui
    std::shared_ptr<nob::Target> app_icon;
    std::filesystem::path generated_dir;
};

inline TaktTargets add_takt(nob::Scope s)
{
    nob::Build& b = s.build();
    const auto gen_dir = b.output_dir() / "generated";

    auto stb_src = b.fetch("stb", {.git = "https://github.com/nothings/stb"});
    auto stb = b.header_lib("stb", stb_src->dir(), /*system=*/true);

    // Pure-C fixed-point MP3 encoder (zero external runtime dependencies)
    auto shine_src = b.fetch("shine", {.git = "https://github.com/toots/shine", .ref = "v4.0.1"});
    auto shine = b.static_lib("shine", *shine_src / "src/lib");
    shine->system_include_dir(*shine_src / "src/lib");
    shine->flags.c_std = 11;
    shine->flags.opt = nob::Opt::O2;
    shine->flags.warnings = nob::Warnings::Off;
    shine->flags.sanitize = false;
    if (b.toolchain().msvc_like())
    {
        shine->define("_CRT_SECURE_NO_WARNINGS");
        // only kernels_x86.c looks at it: builds shine without its AVX2 kernels
        shine->flags.compile_flags = {"/U__x86_64__"};
    }
    else
    {
        shine->flags.compile_flags = {"-funroll-loops", "-fsigned-char"};
    }

    auto core = s.static_lib("takt_core", "src/core");
    core->include_dir("src/core", /*is_public=*/true);
    core->link(stb);
    core->link(shine);
    if (!nob::target_windows)
    {
        core->link_lib("m");
    }
    else
    {
        core->define("NOMINMAX", /*is_public=*/true);
        core->define("_CRT_SECURE_NO_WARNINGS", /*is_public=*/true);
    }

    // tools/bin2inc turns a file into a C byte list (.inc) for embedding; only part of the build when needed.
    std::shared_ptr<nob::Target> bin2inc;
    auto get_bin2inc = [&]()
    {
        if (!bin2inc)
        {
            bin2inc = s.executable("takt_bin2inc");
            bin2inc->add_source("tools/bin2inc.cpp");
            bin2inc->flags.opt = nob::Opt::O2;
        }
        return bin2inc;
    };

    const bool want_embed_fonts = b.flag("embed-fonts", true, "fetch and embed Bravura (SMuFL) and DejaVu fonts");
    if (want_embed_fonts)
    {
        auto bravura_src = b.fetch(
            "bravura", {.url = "https://github.com/steinbergmedia/bravura/archive/refs/tags/bravura-1.482.tar.gz"});
        auto dejavu_src = b.fetch("dejavu-fonts", {.url = "https://github.com/dejavu-fonts/dejavu-fonts/releases/"
                                                          "download/version_2_37/dejavu-fonts-ttf-2.37.zip"});

        const auto staged_bravura = gen_dir / "Bravura.otf";
        const auto staged_serif = gen_dir / "DejaVuSerif.ttf";
        const auto staged_sans = gen_dir / "DejaVuSans.ttf";
        const auto staged_mono = gen_dir / "DejaVuSansMono.ttf";

        const auto bravura_inc = gen_dir / "takt_font_bravura.inc";
        const auto serif_inc = gen_dir / "takt_font_serif.inc";
        const auto sans_inc = gen_dir / "takt_font_sans.inc";
        const auto mono_inc = gen_dir / "takt_font_mono.inc";

        auto font_stage = b.custom("takt_font_stage");
        font_stage->add_copy(bravura_src->dir() / "redist/otf/Bravura.otf", staged_bravura);
        font_stage->add_copy(dejavu_src->dir() / "ttf/DejaVuSerif.ttf", staged_serif);
        font_stage->add_copy(dejavu_src->dir() / "ttf/DejaVuSans.ttf", staged_sans);
        font_stage->add_copy(dejavu_src->dir() / "ttf/DejaVuSansMono.ttf", staged_mono);

        auto font_embed = b.custom("takt_font_embed");
        font_embed->link(font_stage);
        for (const auto& [font, inc] : {std::pair{staged_bravura, bravura_inc}, std::pair{staged_serif, serif_inc},
                                        std::pair{staged_sans, sans_inc}, std::pair{staged_mono, mono_inc}})
        {
            font_embed->add_command(get_bin2inc(), {font.string(), inc.string()}, {font}, {inc});
        }

        core->link(font_embed);
        core->add_include_dir(gen_dir, /*is_public=*/false, /*system=*/false);
        core->define("TAKT_EMBED_FONTS=1", /*is_public=*/true);
    }

    TaktTargets out{core, nullptr, nullptr, nullptr, nullptr, gen_dir};

    const bool want_grammar = b.flag("grammar", true, "build Tree-sitter grammar shared library (takt.so / takt.dll)");
    if (want_grammar)
    {
        // a C library that editors load, without the sanitizers of the program
        auto grammar = s.shared_lib("takt_grammar");
        grammar->add_source("editors/tree-sitter-takt/src/parser.c");
        grammar->include_dir("editors/tree-sitter-takt/src", /*is_public=*/false);
        grammar->output_name = nob::target_windows ? "takt.dll" : (nob::target_apple ? "takt.dylib" : "takt.so");
        grammar->flags.c_std = 11;
        grammar->flags.opt = nob::Opt::O2;
        grammar->flags.warnings = nob::Warnings::Off;
        grammar->flags.sanitize = false;
        if (b.toolchain().msvc_like())
        {
            grammar->flags.link_flags.push_back("/EXPORT:tree_sitter_takt");
        }
        out.grammar = grammar;
    }

    const bool want_gui = b.flag("gui", true, "build SDL3 + Dear ImGui desktop editor");
    if (want_gui)
    {
        auto sdl = b.cmake(
            b.fetch("SDL3", {.git = "https://github.com/libsdl-org/SDL", .ref = "release-3.4.18"}),
            {.targets = {"SDL3::SDL3-static"}, .options = {"SDL_SHARED=OFF", "SDL_STATIC=ON", "SDL_TEST_LIBRARY=OFF"}});

        auto imgui_src = b.fetch("imgui", {.git = "https://github.com/ocornut/imgui", .ref = "docking"});
        auto make_imgui = [&](const std::string& name)
        {
            auto lib = b.static_lib(name);
            lib->add_sources(imgui_src->dir(), /*recursive=*/false)
                .add_source(*imgui_src / "backends/imgui_impl_sdl3.cpp")
                .add_source(*imgui_src / "backends/imgui_impl_sdlrenderer3.cpp")
                .add_source(*imgui_src / "misc/cpp/imgui_stdlib.cpp")
                .system_include_dir(imgui_src->dir())
                .system_include_dir(*imgui_src / "backends")
                .system_include_dir(*imgui_src / "misc/cpp");
            lib->flags.warnings = nob::Warnings::Off;
            lib->flags.opt = nob::Opt::O2;
            lib->link(sdl);
            return lib;
        };
        auto imgui = make_imgui("imgui");
        out.imgui = imgui;

        // Window icon in a few sizes (SDL hands the best one to the window manager), made from
        // assets/takt.svg by tools/gen_icons.sh.
        auto app_icon = b.custom("takt_app_icon");
        for (const int size : {16, 32, 48, 256})
        {
            const auto png = s.path("assets/icons/takt-" + std::to_string(size) + ".png");
            const auto inc = gen_dir / ("takt_icon_" + std::to_string(size) + ".inc");
            app_icon->add_command(get_bin2inc(), {png.string(), inc.string()}, {png}, {inc});
        }
        out.app_icon = app_icon;

        // GUI tests drive the real editor through Dear ImGui Test Engine, which needs Dear ImGui
        // compiled with its hooks: a second copy of the library, so the editor itself stays clean.
        const bool want_gui_tests =
            b.flag("gui-tests", false, "build gui_tests with Dear ImGui Test Engine (see tests/gui/)");
        if (want_gui_tests)
        {
            auto te_src = b.fetch("imgui_test_engine", {.git = "https://github.com/ocornut/imgui_test_engine"});
            auto imgui_te = make_imgui("imgui_te");
            imgui_te->add_sources(*te_src / "imgui_test_engine", /*recursive=*/false)
                .system_include_dir(te_src->dir())
                .system_include_dir(*te_src / "imgui_test_engine");
            imgui_te->define("IMGUI_ENABLE_TEST_ENGINE", /*is_public=*/true);
            imgui_te->define("IMGUI_TEST_ENGINE_ENABLE_COROUTINE_STDTHREAD_IMPL=1", /*is_public=*/true);
            out.imgui_te = imgui_te;
        }
    }

    return out;
}
