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
    const auto shine_dir = gen_dir / "shine";
    const auto shine_obj_dir = b.output_dir() / "obj" / "shine";
    auto shine_stage = b.custom("shine_stage");
    shine_stage->add_copy(*shine_src / "src/lib", shine_dir);

    auto shine = b.static_lib("shine");
    shine->link(shine_stage);
    shine->add_include_dir(shine_dir, /*is_public=*/true, /*system=*/true);
    {
        const auto& tc = b.toolchain();
        const std::vector<std::string> shine_files = {
            "bitstream.c",   "huffman.c",  "info.c",      "kernels.c",   "kernels_arm.c", "kernels_x86.c",
            "l3bitstream.c", "l3loop.c",   "l3mdct.c",    "l3subband.c", "layer3.c",      "precomputed_tables.c",
            "psy.c",         "resample.c", "reservoir.c", "tables.c",
        };
        for (const auto& name : shine_files)
        {
            const auto src = shine_dir / name;
            const auto obj =
                shine_obj_dir / (std::filesystem::path(name).stem().string() + (tc.msvc_like() ? ".obj" : ".o"));
            std::vector<std::string> cmd = tc.cxx;
            cmd.insert(cmd.end(), tc.extra_flags.begin(), tc.extra_flags.end());
            if (tc.msvc_like())
            {
                cmd.insert(cmd.end(),
                           {"/nologo", "/TC", "/O2", "/W0", "/D_CRT_SECURE_NO_WARNINGS", "/I" + shine_dir.string()});
                if (name == "kernels_x86.c")
                {
                    cmd.push_back("/U__x86_64__");
                }
                cmd.insert(cmd.end(), {"/c", src.string(), "/Fo" + obj.string()});
            }
            else
            {
                cmd.insert(cmd.end(), {"-x", "c", "-std=c11", "-O2", "-funroll-loops", "-fsigned-char", "-w"});
                if (!nob::target_windows)
                {
                    cmd.push_back("-fPIC");
                }
                cmd.insert(cmd.end(), {"-I" + shine_dir.string(), "-c", src.string(), "-o", obj.string()});
            }
            shine->add_command(std::move(cmd), {src}, {obj});
            shine->add_object(obj);
        }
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

    // tools/bin2inc turns a file into a C byte list (.inc) for embedding; built once when needed.
    const auto bin2inc_exe = gen_dir / (nob::target_windows ? "takt_bin2inc.exe" : "takt_bin2inc");
    std::shared_ptr<nob::Target> bin2inc;
    auto get_bin2inc = [&]()
    {
        if (bin2inc)
        {
            return bin2inc;
        }
        const auto bin2inc_src = s.path("tools/bin2inc.cpp");
        const auto& tc = b.toolchain();
        std::vector<std::string> build_tool_cmd = tc.cxx;
        build_tool_cmd.insert(build_tool_cmd.end(), tc.extra_flags.begin(), tc.extra_flags.end());
        if (tc.msvc_like())
        {
            const auto tool_obj = gen_dir / "takt_bin2inc.obj";
            build_tool_cmd.insert(build_tool_cmd.end(), {"/nologo", "/EHsc", "/std:c++20", "/O2", bin2inc_src.string(),
                                                         "/Fo" + tool_obj.string(), "/Fe" + bin2inc_exe.string()});
        }
        else
        {
            build_tool_cmd.insert(build_tool_cmd.end(),
                                  {"-std=c++20", "-O2", bin2inc_src.string(), "-o", bin2inc_exe.string()});
        }
        bin2inc = b.custom("takt_bin2inc");
        bin2inc->add_command(std::move(build_tool_cmd), {bin2inc_src}, {bin2inc_exe});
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
        font_embed->link(get_bin2inc());
        font_embed->add_command({bin2inc_exe.string(), staged_bravura.string(), bravura_inc.string()},
                                {bin2inc_exe, staged_bravura}, {bravura_inc});
        font_embed->add_command({bin2inc_exe.string(), staged_serif.string(), serif_inc.string()},
                                {bin2inc_exe, staged_serif}, {serif_inc});
        font_embed->add_command({bin2inc_exe.string(), staged_sans.string(), sans_inc.string()},
                                {bin2inc_exe, staged_sans}, {sans_inc});
        font_embed->add_command({bin2inc_exe.string(), staged_mono.string(), mono_inc.string()},
                                {bin2inc_exe, staged_mono}, {mono_inc});

        core->link(font_embed);
        core->add_include_dir(gen_dir, /*is_public=*/false, /*system=*/false);
        core->define("TAKT_EMBED_FONTS=1", /*is_public=*/true);
    }

    TaktTargets out{core, nullptr, nullptr, nullptr, nullptr, gen_dir};

    const bool want_grammar = b.flag("grammar", true, "build Tree-sitter grammar shared library (takt.so / takt.dll)");
    if (want_grammar)
    {
        const auto parser_c = s.path("editors/tree-sitter-takt/src/parser.c");
        const auto parser_h = s.path("editors/tree-sitter-takt/src/tree_sitter/parser.h");
        const auto parser_inc = s.path("editors/tree-sitter-takt/src");
        const auto grammar_out =
            b.output_dir() / (nob::target_windows ? "takt.dll" : (nob::target_apple ? "takt.dylib" : "takt.so"));

        const auto& tc = b.toolchain();
        std::vector<std::string> cmd = tc.cxx;
        cmd.insert(cmd.end(), tc.extra_flags.begin(), tc.extra_flags.end());
        if (tc.msvc_like())
        {
            const auto grammar_obj = b.output_dir() / "takt_grammar.obj";
            cmd.insert(cmd.end(), {"/nologo", "/TC", "/O2", "/LD", "/I" + parser_inc.string(), parser_c.string(),
                                   "/Fo" + grammar_obj.string(), "/Fe" + grammar_out.string(), "/link",
                                   "/EXPORT:tree_sitter_takt"});
        }
        else
        {
            cmd.insert(cmd.end(), {"-x", "c", "-std=c11", "-O2", "-shared"});
            if (!nob::target_windows)
            {
                cmd.push_back("-fPIC");
            }
            cmd.insert(cmd.end(), {"-I" + parser_inc.string(), parser_c.string(), "-o", grammar_out.string()});
        }

        auto grammar = b.custom("takt_grammar");
        grammar->add_command(std::move(cmd), {parser_c, parser_h}, {grammar_out});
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
        app_icon->link(get_bin2inc());
        for (const int size : {16, 32, 48, 256})
        {
            const auto png = s.path("assets/icons/takt-" + std::to_string(size) + ".png");
            const auto inc = gen_dir / ("takt_icon_" + std::to_string(size) + ".inc");
            app_icon->add_command({bin2inc_exe.string(), png.string(), inc.string()}, {bin2inc_exe, png}, {inc});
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
