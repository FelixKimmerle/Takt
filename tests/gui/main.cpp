// GUI tests: run the real editor (takt::ui::App) and drive it with Dear ImGui Test Engine.
//
//     ./nobcpp --gui-tests run gui_tests          # all tests, hidden offscreen window
//     ./build/debug/gui_tests theme               # tests whose name contains "theme"
//     ./build/debug/gui_tests --visible --slow    # watch the mouse move (needs a display)
//     ./build/debug/gui_tests --ui-scale 1.5      # one UI scale instead of 1 and 2
//
// Tests are registered in gui_tests.cpp.

#include "app.hpp"
#include "gui_test_support.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_te_engine.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace takt::gui_tests
{
ui::App* g_app = nullptr;
std::filesystem::path g_settings_path;
} // namespace takt::gui_tests

namespace
{

struct RunResult
{
    int tested = 0;
    int passed = 0;
    bool ok = false;
};

// Runs the (filtered) suite once in a fresh editor at the given UI scale.
RunResult run_suite(float ui_scale, bool visible, bool slow, const std::string& filter)
{
    // A settings file of its own, missing at start: the editor starts from the defaults and the
    // tests can check what it writes.
    std::error_code ec;
    const std::filesystem::path settings_dir =
        std::filesystem::temp_directory_path() / ("takt-gui-tests-" + std::to_string(SDL_GetTicksNS()));
    std::filesystem::remove_all(settings_dir, ec);
    takt::gui_tests::g_settings_path = settings_dir / "settings.ini";

    // Set for every run: SDL_Quit() resets hints.
    // No window, no sound card needed: the offscreen video driver renders in memory and the dummy
    // audio driver still consumes samples in real time, so playback advances like on a desktop.
    // The software renderer keeps GPU drivers out of the process (deterministic, no driver leaks
    // under AddressSanitizer).
    if (!visible)
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
        SDL_SetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION, "0");
    }
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");

    ImGuiTestEngine* engine = nullptr;
    takt::ui::AppOptions opts;
    opts.hidden_window = !visible;
    opts.never_idle = true;
    opts.draw_frames = visible;
    opts.ui_scale = ui_scale;
    opts.settings_path = takt::gui_tests::g_settings_path;
    opts.on_imgui_ready = [&]()
    {
        engine = ImGuiTestEngine_CreateContext();
        ImGuiTestEngineIO& io = ImGuiTestEngine_GetIO(engine);
        io.ConfigVerboseLevel = ImGuiTestVerboseLevel_Warning;
        io.ConfigVerboseLevelOnError = ImGuiTestVerboseLevel_Info;
        io.ConfigRunSpeed = slow ? ImGuiTestRunSpeed_Cinematic : ImGuiTestRunSpeed_Fast;
        io.ConfigLogToTTY = true;
        io.ConfigNoThrottle = true;
        ImGuiTestEngine_Start(engine, ImGui::GetCurrentContext());
        ImGuiTestEngine_InstallDefaultCrashHandler();
        takt::gui_tests::register_tests(engine);
    };

    takt::ui::App app;
    takt::gui_tests::g_app = &app;
    RunResult result;
    if (!app.init(opts))
    {
        return result;
    }
    app.on_after_present = [&]()
    {
        ImGuiTestEngine_PostSwap(engine);
    };
    app.on_imgui_shutdown = [&]()
    {
        ImGuiTestEngine_Stop(engine);
    };

    ImGuiTestEngine_QueueTests(engine, ImGuiTestGroup_Tests, filter.empty() ? nullptr : filter.c_str(),
                               ImGuiTestRunFlags_RunFromCommandLine);
    while (!ImGuiTestEngine_IsTestQueueEmpty(engine) && app.frame())
    {
    }

    ImGuiTestEngineResultSummary summary;
    ImGuiTestEngine_GetResultSummary(engine, &summary);
    app.shutdown(); // destroys the Dear ImGui context, which must go before the engine
    ImGuiTestEngine_DestroyContext(engine);
    takt::gui_tests::g_app = nullptr;
    std::filesystem::remove_all(settings_dir, ec);

    result.tested = summary.CountTested;
    result.passed = summary.CountSuccess;
    result.ok = summary.CountSuccess == summary.CountTested && summary.CountInQueue == 0;
    std::printf("GUI tests at UI scale %g: %d/%d passed\n", ui_scale, result.passed, result.tested);
    return result;
}

} // namespace

int main(int argc, char** argv)
{
    bool visible = false;
    bool slow = false;
    std::vector<float> scales = {1.0f, 2.0f}; // 2: a 200 % screen; the layout is the same in UI units
    std::string filter;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--visible") == 0)
        {
            visible = true;
        }
        else if (std::strcmp(argv[i], "--slow") == 0)
        {
            slow = true;
        }
        else if (std::strcmp(argv[i], "--ui-scale") == 0 && i + 1 < argc)
        {
            scales = {std::max(0.5f, std::strtof(argv[++i], nullptr))};
        }
        else
        {
            filter = argv[i];
        }
    }

    int tested = 0;
    int passed = 0;
    bool ok = true;
    for (const float scale : scales)
    {
        const RunResult r = run_suite(scale, visible, slow, filter);
        tested += r.tested;
        passed += r.passed;
        ok = ok && r.ok && r.tested > 0;
    }
    if (tested == 0)
    {
        std::fprintf(stderr, "No GUI test matches \"%s\"\n", filter.c_str());
        return 1;
    }
    std::printf("GUI tests: %d/%d passed\n", passed, tested);
    return ok ? 0 : 1;
}
