// GUI tests for the editor. Each test drives the real UI with simulated mouse and keyboard input
// and then checks the document (EditorState) or the style. See main.cpp for how to run them.

#include "gui_test_support.hpp"

#include <SDL3/SDL.h>
#include <imgui_internal.h>

#include <string>

namespace takt::gui_tests
{
namespace
{

// A small two-bar score with comments, so tests can check that visual edits keep them.
const char* const kTestScore = "// GUI test score\n"
                               "title: GUI Test\n"
                               "\n"
                               "| C4/4 D4/4 E4/4 F4/4 |  // first bar\n"
                               "| G4/4 A4/4 B4/4 C5/4 |]\n";

// Valid but unformatted, for the Format button and typing tests.
const char* const kMessyScore = "title:GUI Test\n\n|C4/4   D4/4 E4/4 F4/4|   // keep me\n";

std::string pitch_at(size_t measure_idx, size_t event_idx)
{
    const Score& score = editor().score;
    const auto& events = score.staves.at(0).measures.at(measure_idx).events;
    return event_idx < events.size() && !events[event_idx].notes.empty() ? events[event_idx].notes[0].pitch.to_string()
                                                                         : "";
}

void set_mode(ImGuiTestContext* ctx, ui::EditorMode mode)
{
    ctx->SetRef("##HeaderBar");
    const std::string ref = "ModeSwitch/$$" + std::to_string(static_cast<int>(mode)) + "/##Seg";
    ctx->ItemClick(ref.c_str());
    ctx->Yield(3); // the dock layout is rebuilt on the next frame
}

void test_theme_toggle(ImGuiTestContext* ctx)
{
    ui::EditorState& ed = editor();
    ed.theme = ui::ThemeMode::Light;
    ed.dark_paper = false;
    ctx->Yield(2);
    IM_CHECK_GT(luminance(ImGui::GetStyle().Colors[ImGuiCol_WindowBg]), 0.7f);

    ctx->SetRef("##HeaderBar");
    ctx->ItemClick("Dark");
    ctx->Yield(2);
    IM_CHECK(ed.theme == ui::ThemeMode::Dark);
    IM_CHECK(ed.dark_paper); // the paper follows the theme by default
    IM_CHECK_LT(luminance(ImGui::GetStyle().Colors[ImGuiCol_WindowBg]), 0.2f);
    IM_CHECK_LT(luminance(ImGui::GetStyle().Colors[ImGuiCol_FrameBg]), 0.3f);
    IM_CHECK_LT(luminance(ImGui::GetStyle().Colors[ImGuiCol_PopupBg]), 0.2f);

    ctx->ItemClick("Light");
    ctx->Yield(2);
    IM_CHECK(ed.theme == ui::ThemeMode::Light);
    IM_CHECK(!ed.dark_paper);
    IM_CHECK_GT(luminance(ImGui::GetStyle().Colors[ImGuiCol_WindowBg]), 0.7f);
}

void test_mode_switch(ImGuiTestContext* ctx)
{
    auto shown = [](const char* window)
    {
        const ImGuiWindow* w = ImGui::FindWindowByName(window);
        return w != nullptr && w->WasActive;
    };

    set_mode(ctx, ui::EditorMode::SimpleSource);
    IM_CHECK(editor().mode == ui::EditorMode::SimpleSource);
    IM_CHECK(shown("Source (.takt)"));
    IM_CHECK(shown("Sheet"));
    IM_CHECK(!shown("Palette"));
    IM_CHECK(!shown("Inspector"));

    set_mode(ctx, ui::EditorMode::Studio);
    IM_CHECK(editor().mode == ui::EditorMode::Studio);
    IM_CHECK(shown("Source (.takt)"));
    IM_CHECK(shown("Palette"));
    IM_CHECK(shown("Inspector"));

    set_mode(ctx, ui::EditorMode::Visual);
    IM_CHECK(editor().mode == ui::EditorMode::Visual);
    IM_CHECK(!shown("Source (.takt)"));
    IM_CHECK(shown("Palette"));
}

void test_click_and_transpose(ImGuiTestContext* ctx)
{
    set_mode(ctx, ui::EditorMode::Visual);
    load_source(ctx, kTestScore);
    ui::EditorState& ed = editor();

    const EventHit* d4 = find_event(0, 0, 1);
    IM_CHECK(d4 != nullptr);
    ctx->MouseMoveToPos(note_screen_pos(*d4));
    ctx->MouseClick(ImGuiMouseButton_Left);
    ctx->Yield();
    IM_CHECK(ed.sel.valid);
    IM_CHECK_EQ(ed.sel.measure_idx, 0u);
    IM_CHECK_EQ(ed.sel.event_idx, 1u);

    ctx->KeyPress(ImGuiKey_UpArrow);
    ctx->Yield();
    IM_CHECK_STR_EQ(pitch_at(0, 1).c_str(), "E4");
    IM_CHECK_STR_EQ(pitch_at(0, 0).c_str(), "C4"); // neighbours untouched
    IM_CHECK(ed.takt_source.find("// first bar") != std::string::npos);
    IM_CHECK(ed.takt_source.find("// GUI test score") != std::string::npos);

    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Z);
    ctx->Yield();
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), kTestScore); // undo restores the text exactly
    IM_CHECK_STR_EQ(pitch_at(0, 1).c_str(), "D4");
}

void test_rubber_band(ImGuiTestContext* ctx)
{
    set_mode(ctx, ui::EditorMode::Visual);
    load_source(ctx, kTestScore);
    ui::EditorState& ed = editor();

    // Drag from empty paper above-left of the first note to below the third note of bar 1.
    const EventHit* first = find_event(0, 0, 0);
    const EventHit* third = find_event(0, 0, 2);
    const EventHit* fourth = find_event(0, 0, 3);
    IM_CHECK(first && third && fourth);
    const float gap = 0.5f * (fourth->x0 - third->x1); // stay clear of the fourth note
    IM_CHECK_GT(gap, 0.0f);
    const ImVec2 from = to_screen(first->page_idx, first->x0 - 10.0f, first->y0 - 30.0f);
    const ImVec2 to = to_screen(third->page_idx, third->x1 + gap, third->y1 + 10.0f);

    ctx->MouseMoveToPos(from);
    ctx->MouseDown(ImGuiMouseButton_Left);
    ctx->MouseMoveToPos(ImVec2(0.5f * (from.x + to.x), 0.5f * (from.y + to.y)));
    ctx->MouseMoveToPos(to);
    ctx->MouseUp(ImGuiMouseButton_Left);
    ctx->Yield();
    IM_CHECK_EQ(ed.multi_sel.size(), 3u);

    ctx->KeyPress(ImGuiKey_UpArrow); // one undo step for all three notes
    ctx->Yield();
    IM_CHECK_STR_EQ(pitch_at(0, 0).c_str(), "D4");
    IM_CHECK_STR_EQ(pitch_at(0, 1).c_str(), "E4");
    IM_CHECK_STR_EQ(pitch_at(0, 2).c_str(), "F4");
    IM_CHECK_STR_EQ(pitch_at(0, 3).c_str(), "F4");
    IM_CHECK(ed.takt_source.find("// first bar") != std::string::npos);

    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Z);
    ctx->Yield();
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), kTestScore);

    // A plain click on empty paper drops the selection.
    ctx->MouseMoveToPos(from);
    ctx->MouseClick(ImGuiMouseButton_Left);
    ctx->Yield();
    IM_CHECK(!ed.has_multi_selection());
}

void test_middle_click_and_transport(ImGuiTestContext* ctx)
{
    set_mode(ctx, ui::EditorMode::Visual);
    load_source(ctx, kTestScore);
    ui::EditorState& ed = editor();
    Synthesizer& synth = g_app->synth();
    const std::string source_before = ed.takt_source;

    // Middle click on the first note of bar 2: selects it and moves the start point, never edits.
    const EventHit* g4 = find_event(0, 1, 0);
    IM_CHECK(g4 != nullptr);
    ctx->MouseMoveToPos(note_screen_pos(*g4));
    ctx->MouseClick(ImGuiMouseButton_Middle);
    ctx->Yield();
    IM_CHECK_EQ(ed.sel.measure_idx, 1u);
    IM_CHECK_EQ(ed.sel.event_idx, 0u);
    IM_CHECK_EQ(ed.play_start_beat, g4->beat_start);
    IM_CHECK_EQ(synth.current_beat(), g4->beat_start);
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), source_before.c_str());

    ctx->SetRef("##TransportBar");
    ctx->ItemClick("PlayPause/##IconBtn");
    IM_CHECK(synth.is_playing());
    // The dummy audio driver pulls samples in real time; give it up to two seconds.
    const Uint64 deadline = SDL_GetTicks() + 2000;
    while (synth.current_beat() <= g4->beat_start && SDL_GetTicks() < deadline)
    {
        ctx->Yield();
    }
    IM_CHECK_GT(synth.current_beat(), g4->beat_start);

    ctx->ItemClick("Stop/##IconBtn");
    ctx->Yield();
    IM_CHECK(!synth.is_playing());
    IM_CHECK_EQ(synth.current_beat(), g4->beat_start); // back to the start point

    ctx->ItemClick("ToStart/##IconBtn");
    ctx->Yield();
    IM_CHECK_EQ(synth.current_beat(), 0.0);
}

void test_source_panel_tools(ImGuiTestContext* ctx)
{
    set_mode(ctx, ui::EditorMode::SimpleSource);
    const std::string messy = kMessyScore;
    load_source(ctx, messy);
    ui::EditorState& ed = editor();

    ctx->SetRef("Source (.takt)");
    ctx->ItemClick("Format");
    ctx->Yield();
    const FormatResult expected = format_takt_source(messy);
    IM_CHECK(expected.ok);
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), expected.text.c_str());
    IM_CHECK(ed.takt_source.find("// keep me") != std::string::npos);

    // Format is an undo step; formatting formatted text is not, so undo goes straight back.
    ctx->ItemClick("Format");
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Z);
    ctx->Yield();
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), messy.c_str());
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Y);
    ctx->Yield();
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), expected.text.c_str());

    const bool wrap = ed.source_soft_wrap;
    ctx->ItemClick("Soft Wrap");
    IM_CHECK(ed.source_soft_wrap != wrap);
    ctx->ItemClick("Soft Wrap");
    IM_CHECK(ed.source_soft_wrap == wrap);
    set_mode(ctx, ui::EditorMode::Visual);
}

void test_source_typing_undo(ImGuiTestContext* ctx)
{
    set_mode(ctx, ui::EditorMode::SimpleSource);
    const std::string messy = kMessyScore;
    load_source(ctx, messy);
    ui::EditorState& ed = editor();

    // Type at the end of the text while the editor has focus.
    ctx->ItemClick("//Source (.takt)/##TaktSource/##Input");
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_End);
    ctx->KeyChars("|G4/1|]");
    ctx->Yield();
    const std::string typed = messy + "|G4/1|]";
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), typed.c_str());
    IM_CHECK(ed.source_editor_focused);
    IM_CHECK_EQ(ed.score.measure_count(), 2);

    // Format with the shortcut while still typing, then undo both steps without leaving the editor.
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_F);
    ctx->Yield();
    const std::string formatted = format_takt_source(typed).text;
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), formatted.c_str());

    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Z);
    ctx->Yield();
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), typed.c_str());
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Z);
    ctx->Yield();
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), messy.c_str());
    IM_CHECK_EQ(ed.score.measure_count(), 1);
    IM_CHECK(ed.source_editor_focused); // undo does not steal focus

    // Redo replays both, and typing after an undo works on the restored text.
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z);
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Y);
    ctx->Yield();
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), formatted.c_str());
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_End);
    ctx->KeyChars("// done");
    ctx->Yield();
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), (formatted + "// done").c_str());

    ctx->KeyPress(ImGuiKey_Escape);
    set_mode(ctx, ui::EditorMode::Visual);
}

void test_title_field_undo(ImGuiTestContext* ctx)
{
    set_mode(ctx, ui::EditorMode::Visual);
    load_source(ctx, kTestScore);
    ui::EditorState& ed = editor();

    ctx->SetRef("Inspector");
    ctx->ItemClick("**/##Title"); // just focusing the field records nothing
    ctx->KeyPress(ImGuiKey_Enter);
    IM_CHECK(ed.undo_stack.empty());

    ctx->ItemClick("**/##Title");
    ctx->KeyPress(ImGuiKey_End);
    ctx->KeyChars(" Two");
    ctx->KeyPress(ImGuiKey_Enter);
    ctx->Yield();
    IM_CHECK_STR_EQ(ed.score.title.c_str(), "GUI Test Two");
    IM_CHECK(ed.takt_source.find("title: GUI Test Two") != std::string::npos);
    IM_CHECK_EQ(ed.undo_stack.size(), 1u); // four keystrokes, one step

    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Z);
    ctx->Yield();
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), kTestScore);
}

void test_file_menu_new_score(ImGuiTestContext* ctx)
{
    load_source(ctx, kTestScore);
    ui::EditorState& ed = editor();
    ed.current_file_path = "/tmp/takt-gui-test-not-written.takt";

    ctx->SetRef("##HeaderBar");
    ctx->ItemClick("File");
    ctx->SetRef("//$FOCUSED");
    ctx->ItemClick("New Blank Score");
    ctx->Yield(2);
    IM_CHECK(ed.current_file_path.empty());
    IM_CHECK(ed.takt_source.find("GUI Test") == std::string::npos);
    IM_CHECK_EQ(ed.score.staves.size(), 1u);

    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Z); // a new document starts a fresh history
    ctx->Yield();
    IM_CHECK(ed.takt_source.find("GUI Test") == std::string::npos);
}

void add(ImGuiTestEngine* engine, const char* name, ImGuiTestTestFunc* func)
{
    ImGuiTest* t = IM_REGISTER_TEST(engine, "takt", name);
    t->TestFunc = func;
}

} // namespace

void register_tests(ImGuiTestEngine* engine)
{
    add(engine, "theme_toggle", test_theme_toggle);
    add(engine, "mode_switch", test_mode_switch);
    add(engine, "click_and_transpose", test_click_and_transpose);
    add(engine, "rubber_band", test_rubber_band);
    add(engine, "middle_click_and_transport", test_middle_click_and_transport);
    add(engine, "source_panel_tools", test_source_panel_tools);
    add(engine, "source_typing_undo", test_source_typing_undo);
    add(engine, "title_field_undo", test_title_field_undo);
    add(engine, "file_menu_new_score", test_file_menu_new_score);
}

} // namespace takt::gui_tests
