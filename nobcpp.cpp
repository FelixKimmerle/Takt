// Build script for Takt, see https://github.com/FelixKimmerle/nobcpp
//
//     c++ -std=c++20 -o nobcpp nobcpp.cpp   # once, rebuilds itself afterwards
//     ./nobcpp run takt                     # launch desktop sheet music editor
//     ./nobcpp release                      # build/release/takt and takt_cli
//     ./nobcpp run tests                    # unit & export verification tests
//     ./nobcpp --no-gui run tests           # core-only build & tests without SDL3/ImGui
//     ./nobcpp --gui-tests run gui_tests    # drive the editor with Dear ImGui Test Engine
//     ./nobcpp asan                         # AddressSanitizer + UBSan build (build/asan)
//     CXX=clang++ ./nobcpp --fuzz --no-gui  # libFuzzer target fuzz_takt, see tests/fuzz/fuzz_takt.cpp
#include "nobcpp.hpp"

#include "takt_build.hpp"

int main(int argc, char** argv)
{
    nob::rebuild_self(__FILE__, argc, argv, {"nobcpp.hpp", "takt_build.hpp"});

    nob::Build b(argc, argv);
    b.flags.std = 20;
    b.flags.warnings = nob::Warnings::Extra;

    const bool static_runtime =
        b.flag("static-runtime", false, "statically link libstdc++ and libgcc on Linux for portable releases");
    if (static_runtime && !nob::target_windows && !nob::target_apple)
    {
        b.flags.link_flags.push_back("-static-libstdc++");
        b.flags.link_flags.push_back("-static-libgcc");
    }

    // Fuzzing: instrument everything for coverage and sanitizers, then link fuzz_takt with libFuzzer.
    const bool fuzz = b.flag("fuzz", false, "build the libFuzzer target fuzz_takt (needs clang)",
                             /*affects_build_dir=*/true);
    if (fuzz)
    {
        b.flags.sanitizers = {"address", "undefined"};
        b.flags.compile_flags.push_back("-fsanitize=fuzzer-no-link");
    }

    auto takt = add_takt(b.scope("."));

    auto cli = b.executable("takt_cli", "src/cli");
    cli->link(takt.core);

    auto lsp = b.executable("takt_lsp", "src/lsp");
    lsp->link(takt.core);

    if (takt.imgui)
    {
        auto app = b.executable("takt", "src/app");
        app->link(takt.core);
        app->link(takt.imgui);
        app->link(takt.app_icon);
        app->add_include_dir(takt.generated_dir, /*is_public=*/false, /*system=*/false); // takt_icon_*.inc
        if (nob::target_windows)
        {
            // A GUI program: no console window pops up next to the editor (main() stays the entry).
            // assets/takt.rc puts the icon into takt.exe for Explorer, shortcuts and the taskbar.
            const auto& tc = b.toolchain();
            const auto res = takt.generated_dir / "takt.res";
            if (tc.msvc_like())
            {
                app->flags.link_flags.push_back("/SUBSYSTEM:WINDOWS");
                app->flags.link_flags.push_back("/ENTRY:mainCRTStartup");
                const char* rc = tc.family == nob::Family::ClangCl ? "llvm-rc" : "rc";
                app->add_command({rc, "/nologo", "/i", "assets", "/fo", res.string(), "assets/takt.rc"},
                                 {"assets/takt.rc", "assets/icons/takt.ico"}, {res});
            }
            else
            {
                app->flags.link_flags.push_back("-mwindows");
                const auto res_obj = takt.generated_dir / "takt_res.o";
                app->add_command(
                    {"windres", "--include-dir=assets", "assets/takt.rc", "-O", "coff", "-o", res_obj.string()},
                    {"assets/takt.rc", "assets/icons/takt.ico"}, {res_obj});
            }
            app->add_object(tc.msvc_like() ? res : takt.generated_dir / "takt_res.o");
        }

        // Editor document-model tests (EditorState only needs ImGui headers, no window).
        auto app_tests = b.executable("app_tests", "tests/app");
        app_tests->add_source("src/app/editor_state.cpp");
        app_tests->add_source("src/app/file_dialogs.cpp");
        app_tests->add_source("src/app/settings.cpp");
        app_tests->include_dir("src/app");
        app_tests->include_dir("tests/common"); // test_support.hpp
        app_tests->link(takt.core);
        app_tests->link(takt.imgui);
    }

    // The whole editor (src/app without main.cpp) under Dear ImGui Test Engine.
    if (takt.imgui_te)
    {
        auto gui_tests = b.executable("gui_tests", "tests/gui");
        gui_tests->add_sources("src/app", {.recursive = false, .exclude = {"main.cpp"}});
        gui_tests->include_dir("src/app");
        gui_tests->link(takt.core);
        gui_tests->link(takt.app_icon);
        gui_tests->add_include_dir(takt.generated_dir, /*is_public=*/false, /*system=*/false);
        gui_tests->link(takt.imgui_te);
    }

    auto tests = b.executable("tests", "tests/core");
    tests->include_dir("tests/common"); // test_support.hpp, text_contracts.hpp
    tests->link(takt.core);

    if (fuzz)
    {
        auto fuzz_takt = b.executable("fuzz_takt", "tests/fuzz");
        fuzz_takt->link(takt.core);
        fuzz_takt->include_dir("tests/common"); // text_contracts.hpp
        fuzz_takt->flags.link_flags.push_back("-fsanitize=fuzzer");
    }

    return b.run();
}
