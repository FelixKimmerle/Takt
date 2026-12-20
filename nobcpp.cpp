// Build script for Takt, see https://github.com/FelixKimmerle/nobcpp
//
//     c++ -std=c++20 -o nobcpp nobcpp.cpp   # once, rebuilds itself afterwards
//     ./nobcpp run takt                     # launch desktop sheet music editor
//     ./nobcpp release                      # build/release/takt and takt_cli
//     ./nobcpp run tests                    # unit & export verification tests
//     ./nobcpp --no-gui run tests           # core-only build & tests without SDL3/ImGui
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

        // Editor document-model tests (EditorState only needs ImGui headers, no window).
        auto app_tests = b.executable("app_tests", "tests_app");
        app_tests->add_source("src/app/editor_state.cpp");
        app_tests->include_dir("src/app");
        app_tests->link(takt.core);
        app_tests->link(takt.imgui);
    }

    auto tests = b.executable("tests", "tests");
    tests->link(takt.core);

    return b.run();
}
