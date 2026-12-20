// GUI tests: run the real editor (takt::ui::App) and drive it with Dear ImGui Test Engine.
//
//     ./nobcpp --gui-tests run gui_tests          # all tests, hidden offscreen window
//     ./build/debug/gui_tests theme               # tests whose name contains "theme"
//     ./build/debug/gui_tests --visible --slow    # watch the mouse move (needs a display)
//
// Tests are registered in gui_tests.cpp.

#include "app.hpp"
#include "gui_test_support.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_te_engine.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace takt::gui_tests
{
ui::App* g_app = nullptr;
} // namespace takt::gui_tests

int main(int argc, char** argv)
{
    bool visible = false;
    bool slow = false;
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
        else
        {
            filter = argv[i];
        }
    }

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
    if (!app.init(opts))
    {
        return 1;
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

    if (summary.CountTested == 0)
    {
        std::fprintf(stderr, "No GUI test matches \"%s\"\n", filter.c_str());
        return 1;
    }
    std::printf("GUI tests: %d/%d passed\n", summary.CountSuccess, summary.CountTested);
    return summary.CountSuccess == summary.CountTested && summary.CountInQueue == 0 ? 0 : 1;
}
