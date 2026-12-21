// GUI tests for the editor. Each test drives the real UI with simulated mouse and keyboard input
// and then checks the document (EditorState) or the style. See main.cpp for how to run them.

#include "code_editor.hpp"
#include "gui_test_support.hpp"

#include <SDL3/SDL.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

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

// While playing, the sheet follows the playhead, but leaves the user alone who scrolls away.
void test_scroll_while_playing(ImGuiTestContext* ctx)
{
    set_mode(ctx, ui::EditorMode::Visual);
    std::string text = "title: Long\n\n";
    for (int i = 0; i < 80; ++i)
    {
        text += "| C4/4 D4/4 E4/4 F4/4 ";
    }
    load_source(ctx, text + "|]\n");
    ui::EditorState& ed = editor();
    Synthesizer& synth = g_app->synth();
    const ImGuiWindow* sheet = ImGui::FindWindowByName("Sheet");
    IM_CHECK(sheet != nullptr && sheet->ScrollMax.y > 600.0f);

    ctx->SetRef("##TransportBar");
    ctx->ItemClick("PlayPause/##IconBtn");
    IM_CHECK(synth.is_playing());
    ctx->MouseMoveToPos(ImVec2(sheet->Pos.x + sheet->Size.x * 0.5f, sheet->Pos.y + 200.0f));
    ctx->MouseWheelY(-12.0f);
    ctx->Yield(3);
    const float scrolled = sheet->Scroll.y;
    IM_CHECK_GT(scrolled, 300.0f);
    ctx->Yield(10);
    IM_CHECK_EQ(sheet->Scroll.y, scrolled); // no jump back
    IM_CHECK(!ed.follow_playhead);

    ctx->MouseWheelY(30.0f); // back at the playhead: following again
    ctx->Yield(3);
    IM_CHECK(ed.follow_playhead);
    synth.seek_beat(200.0); // the playhead moves out of view by itself
    ctx->Yield(3);
    IM_CHECK_GT(sheet->Scroll.y, 300.0f);

    ctx->ItemClick("Stop/##IconBtn");
    ctx->ItemClick("ToStart/##IconBtn");
    ctx->Yield();
}

void test_remove_accidental(ImGuiTestContext* ctx)
{
    set_mode(ctx, ui::EditorMode::Visual);
    load_source(ctx, kTestScore);
    ui::EditorState& ed = editor();
    ed.tool = ui::EditTool::Select;
    ed.sel = {true, 0, 0, 0, 0};
    ctx->Yield();
    ctx->SetRef("Palette");
    ctx->ItemClick("**/Sharp #");
    IM_CHECK_STR_EQ(pitch_at(0, 0).c_str(), "C#4");
    IM_CHECK_EQ(ed.input_accidental, ui::EditorState::kNoAccidental); // later notes stay plain
    ctx->ItemClick("**/Sharp #");
    IM_CHECK_STR_EQ(pitch_at(0, 0).c_str(), "C4");
    ctx->ItemClick("**/Flat b");
    ctx->ItemClick("**/None");
    IM_CHECK_STR_EQ(pitch_at(0, 0).c_str(), "C4");
}

// Each click rebuilds the score while the panels are being drawn (caught stale pointers under ASan).
void test_edit_buttons(ImGuiTestContext* ctx)
{
    set_mode(ctx, ui::EditorMode::Visual);
    load_source(ctx, kTestScore);
    ui::EditorState& ed = editor();
    ed.sel = {true, 0, 0, 0, 0};
    ctx->Yield();
    ctx->SetRef("Palette");
    for (const char* button : {"**/Slur ( )", "**/Staccato", "**/Accent", "**/Tenuto", "**/Fermata", "**/mf"})
    {
        ctx->ItemClick(button);
    }
    IM_CHECK(ed.selected_event_in_slur());
    ctx->ItemClick("**/Tie ~"); // C to D: refused with an explanation
    IM_CHECK(!ed.selected_note()->tie_start);
    IM_CHECK(!ed.status_msg.empty());

    ctx->SetRef("Inspector");
    ctx->ItemClick("**/Slur longer");
    IM_CHECK(ed.score.staves[0].measures[0].events[2].slur_end);
    ctx->ItemClick("**/Slur shorter");
    IM_CHECK(ed.score.staves[0].measures[0].events[1].slur_end);
    ctx->ItemClick("**/+ Stack 3rd");
    IM_CHECK_EQ(ed.selected_event()->notes.size(), 2u);
    ctx->ItemClick("**/To Rest");
    IM_CHECK(ed.selected_event()->is_rest);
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

void test_source_font_size(ImGuiTestContext* ctx)
{
    set_mode(ctx, ui::EditorMode::SimpleSource);
    load_source(ctx, kMessyScore);
    ui::EditorState& ed = editor();
    ed.change_source_font_size(0);

    // Ctrl+Wheel over a long text: the font changes and the text does not scroll (down would scroll).
    std::string long_text = kMessyScore;
    for (int i = 0; i < 120; ++i)
    {
        long_text += "// filler line " + std::to_string(i) + "\n";
    }
    load_source(ctx, long_text);
    ctx->MouseMove("//Source (.takt)/##TaktSource/##Input");
    const ImGuiWindow* text_window = ImGui::GetCurrentContext()->HoveredWindow;
    IM_CHECK(text_window != nullptr && text_window->ScrollMax.y > 0.0f);
    ctx->KeyDown(ImGuiMod_Ctrl);
    ctx->MouseWheelY(-1.0f);
    ctx->MouseWheelY(-1.0f);
    ctx->KeyUp(ImGuiMod_Ctrl);
    ctx->Yield(2);
    IM_CHECK_EQ(ed.source_font_px, ui::kMonoFontPx - 2.0f);
    IM_CHECK_EQ(text_window->Scroll.y, 0.0f);
    ctx->KeyDown(ImGuiMod_Ctrl);
    for (int i = 0; i < 5; ++i)
    {
        ctx->MouseWheelY(1.0f);
    }
    ctx->KeyUp(ImGuiMod_Ctrl);
    ctx->Yield(2);
    IM_CHECK_EQ(ed.source_font_px, ui::kMonoFontPx + 3.0f);
    IM_CHECK_EQ(text_window->Scroll.y, 0.0f);
    // Control: without Ctrl the same wheel scrolls the text and leaves the font alone.
    ctx->MouseWheelY(-1.0f);
    ctx->Yield(2);
    IM_CHECK_GT(text_window->Scroll.y, 0.0f);
    IM_CHECK_EQ(ed.source_font_px, ui::kMonoFontPx + 3.0f);
    const std::string text_long = ed.takt_source;

    // Keyboard while typing: Ctrl+Minus, Ctrl+Plus (the '=' key), Ctrl+0. None of them edit the text.
    ctx->ItemClick("//Source (.takt)/##TaktSource/##Input");
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Minus);
    IM_CHECK_EQ(ed.source_font_px, ui::kMonoFontPx + 2.0f);
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Equal);
    IM_CHECK_EQ(ed.source_font_px, ui::kMonoFontPx + 3.0f);
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_0);
    IM_CHECK_EQ(ed.source_font_px, ui::kMonoFontPx);
    ctx->Yield();
    IM_CHECK_STR_EQ(ed.takt_source.c_str(), text_long.c_str());
    IM_CHECK(ed.undo_stack.empty()); // font size is a view setting, not an edit

    // The size is clamped.
    for (int i = 0; i < 40; ++i)
    {
        ed.change_source_font_size(1);
    }
    IM_CHECK_EQ(ed.source_font_px, 32.0f);
    ed.change_source_font_size(0);

    ctx->KeyPress(ImGuiKey_Escape);
    set_mode(ctx, ui::EditorMode::Visual);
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

// The View menu changes the theme and the interface size; a larger size means fewer UI units on
// the same window, and the menu keeps working at the new scale.
void test_view_menu(ImGuiTestContext* ctx)
{
    ui::EditorState& ed = editor();
    ed.ui_size = 1.0f;
    ed.theme = ui::ThemeMode::Light;
    ed.dark_paper = false;
    ctx->Yield(3);
    const float width_100 = ImGui::GetMainViewport()->Size.x;

    ctx->SetRef("##HeaderBar");
    ctx->ItemClick("View");
    ctx->SetRef("//$FOCUSED");
    ctx->ItemClick("Interface Size/+");
    ctx->Yield(3);
    IM_CHECK_EQ(ed.ui_size, 1.1f);
    IM_CHECK_LT(std::abs(ImGui::GetMainViewport()->Size.x - width_100 / 1.1f), 1.0f);
    ctx->ItemClick("Interface Size/+");
    ctx->Yield(3);
    IM_CHECK_EQ(ed.ui_size, 1.25f);
    ctx->ItemClick("Interface Size/-");
    ctx->Yield(3);
    IM_CHECK_EQ(ed.ui_size, 1.1f);
    ctx->ItemClick("Interface Size/###UiSize"); // clicking the value resets it
    ctx->Yield(3);
    IM_CHECK_EQ(ed.ui_size, 1.0f);
    IM_CHECK_EQ(ImGui::GetMainViewport()->Size.x, width_100);

    ctx->ItemClick("Source Font Size/+");
    IM_CHECK_EQ(ed.source_font_px, ui::kMonoFontPx + 1.0f);
    ctx->ItemClick("Source Font Size/###SourceFontSizeMenu");
    IM_CHECK_EQ(ed.source_font_px, ui::kMonoFontPx);

    ctx->ItemClick("Dark Theme");
    ctx->Yield(2);
    IM_CHECK(ed.theme == ui::ThemeMode::Dark);
    IM_CHECK(ed.dark_paper);
    ctx->SetRef("##HeaderBar");
    ctx->ItemClick("Light");
    ctx->Yield(2);
    IM_CHECK(ed.theme == ui::ThemeMode::Light);
}

// Every item of a window lies inside it horizontally and every button label fits its button.
void check_window_fits(ImGuiTestContext* ctx, const char* window_ref)
{
    ImGuiTestItemList items;
    ctx->GatherItems(&items, window_ref);
    IM_CHECK_GT(items.GetSize(), 0);
    const float pad = ImGui::GetStyle().FramePadding.x;
    for (const ImGuiTestItemInfo& item : items)
    {
        if (item.Window == nullptr || item.RectFull.GetWidth() <= 0.0f)
        {
            continue;
        }
        const ImRect inner = item.Window->InnerRect;
        if (item.RectFull.Min.x < inner.Min.x - 0.5f || item.RectFull.Max.x > inner.Max.x + 0.5f)
        {
            IM_ERRORF("'%s' in %s sticks out: x %.1f..%.1f, window %.1f..%.1f", item.DebugLabel, window_ref,
                      item.RectFull.Min.x, item.RectFull.Max.x, inner.Min.x, inner.Max.x);
        }
        const size_t len = std::strlen(item.DebugLabel);
        if (len > 0 && len < sizeof(item.DebugLabel) - 1 && item.DebugLabel[0] != '#')
        {
            const float text_w = ImGui::CalcTextSize(item.DebugLabel, nullptr, true).x;
            if (text_w > item.RectFull.GetWidth() - 2.0f * pad + 0.5f)
            {
                IM_ERRORF("label '%s' in %s is cut off: text %.1f, item %.1f", item.DebugLabel, window_ref, text_w,
                          item.RectFull.GetWidth());
            }
        }
    }
}

// Header controls stay on screen and do not overlap each other.
void check_header_fits(ImGuiTestContext* ctx)
{
    ImGuiTestItemList items;
    ctx->GatherItems(&items, "//##HeaderBar");
    std::vector<ImRect> rects;
    for (const ImGuiTestItemInfo& item : items)
    {
        if (item.RectFull.GetWidth() > 0.0f)
        {
            rects.push_back(item.RectFull);
        }
    }
    IM_CHECK_GE(rects.size(), 8u); // File, View, 3 modes, tempo, instrument, Export, theme
    const float right = ImGui::GetMainViewport()->Size.x;
    for (size_t i = 0; i < rects.size(); ++i)
    {
        IM_CHECK_LE(rects[i].Max.x, right);
        for (size_t j = i + 1; j < rects.size(); ++j)
        {
            const bool overlap = rects[i].Min.x < rects[j].Max.x - 0.5f && rects[j].Min.x < rects[i].Max.x - 0.5f &&
                                 rects[i].Min.y < rects[j].Max.y - 0.5f && rects[j].Min.y < rects[i].Max.y - 0.5f;
            IM_CHECK(!overlap);
        }
    }
}

// The layout fits at the default window (1440 x 900 UI units) and at the smallest the UI size
// allows (1024 x 640), in every mode. The side panels keep their width; the sheet absorbs the rest.
void test_layout_fits(ImGuiTestContext* ctx)
{
    ui::EditorState& ed = editor();
    ed.score.title = "A rather long title that has to give way to the mode switch";
    for (const float size : {1.0f, 1440.0f / 1024.0f})
    {
        ed.ui_size = size;
        ctx->Yield(3);
        for (const ui::EditorMode mode : {ui::EditorMode::Visual, ui::EditorMode::Studio, ui::EditorMode::SimpleSource})
        {
            set_mode(ctx, mode);
            ctx->Yield(2);
            ctx->LogInfo("UI size %.2f, mode %d, %.0f x %.0f units", size, static_cast<int>(mode),
                         ImGui::GetMainViewport()->Size.x, ImGui::GetMainViewport()->Size.y);
            check_header_fits(ctx);
            if (mode != ui::EditorMode::SimpleSource)
            {
                check_window_fits(ctx, "//Palette");
                check_window_fits(ctx, "//Inspector");
            }
            if (mode != ui::EditorMode::Visual)
            {
                check_window_fits(ctx, "//Source (.takt)");
            }
            if (mode == ui::EditorMode::Visual)
            {
                IM_CHECK_LT(std::abs(ctx->GetWindowByRef("//Palette")->Size.x - 252.0f), 2.0f);
            }
        }
    }
    ed.ui_size = 1.0f;
    set_mode(ctx, ui::EditorMode::Visual);
}

// Settings changed in the UI are written to the settings file right away.
void test_settings_saved(ImGuiTestContext* ctx)
{
    ui::EditorState& ed = editor();
    ed.theme = ui::ThemeMode::Light;
    ed.dark_paper = false;
    ctx->Yield(2);
    ctx->SetRef("##HeaderBar");
    ctx->ItemClick("Dark");
    ctx->Yield(2);
    ui::Settings saved = ui::load_settings(g_settings_path);
    IM_CHECK(saved.theme == ui::ThemeMode::Dark);
    IM_CHECK(saved.dark_paper);

    ed.change_source_font_size(2);
    ed.ui_size = 1.25f;
    ctx->Yield(2);
    saved = ui::load_settings(g_settings_path);
    IM_CHECK_EQ(saved.source_font_px, ui::kMonoFontPx + 2.0f);
    IM_CHECK_EQ(saved.ui_size, 1.25f);

    ctx->ItemClick("Light");
    ed.change_source_font_size(0);
    ed.ui_size = 1.0f;
    ctx->Yield(2);
    IM_CHECK(ui::load_settings(g_settings_path) == ui::Settings{});
}

// The drawn frame covers the whole window at every UI scale: the bottom-right pixel belongs to the
// Inspector panel, not to the bare canvas around a frame drawn too small.
void test_frame_fills_window(ImGuiTestContext* ctx)
{
    set_mode(ctx, ui::EditorMode::Visual);
    ui::EditorState& ed = editor();
    ed.theme = ui::ThemeMode::Light;
    ctx->Yield(2);

    SDL_Color corner{};
    int width = 0;
    g_app->set_draw_frames(true);
    g_app->on_before_present = [&]()
    {
        if (SDL_Surface* frame = SDL_RenderReadPixels(g_app->renderer(), nullptr))
        {
            width = frame->w;
            SDL_ReadSurfacePixel(frame, frame->w - 3, frame->h - 3, &corner.r, &corner.g, &corner.b, &corner.a);
            SDL_DestroySurface(frame);
        }
    };
    ctx->Yield(2);
    g_app->on_before_present = nullptr;
    g_app->set_draw_frames(false);

    IM_CHECK_EQ(width, static_cast<int>(std::lround(ImGui::GetMainViewport()->Size.x * g_app->ui_scale())));
    const ui::UiPalette pal = ui::get_palette(ed.theme);
    auto close_to = [&](const ImVec4& c)
    {
        return std::abs(corner.r - c.x * 255.0f) < 4.0f && std::abs(corner.g - c.y * 255.0f) < 4.0f &&
               std::abs(corner.b - c.z * 255.0f) < 4.0f;
    };
    IM_CHECK(close_to(pal.sidebar_bg));
    IM_CHECK(!close_to(pal.canvas_bg));
}

// Sheet zoom shortcuts (Ctrl+=, Ctrl+-, Ctrl+0) and fit-width (Ctrl+9 + View menu).
void test_sheet_zoom_and_fit_width(ImGuiTestContext* ctx)
{
    ui::EditorState& ed = g_app->editor();
    ed.zoom = ui::EditorState::kDefaultZoom;
    ctx->Yield(2);

    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Equal);
    ctx->Yield(1);
    IM_CHECK_GT(ed.zoom, ui::EditorState::kDefaultZoom);

    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_Minus);
    ctx->Yield(1);
    IM_CHECK_LT(std::abs(ed.zoom - ui::EditorState::kDefaultZoom), 0.001f);

    ed.zoom = 0.7f;
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_0);
    ctx->Yield(1);
    IM_CHECK_EQ(ed.zoom, ui::EditorState::kDefaultZoom);

    // Fit width fills the Sheet viewport width minus side margins.
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_9);
    ctx->Yield(3);
    const ImGuiWindow* sheet = ImGui::FindWindowByName("Sheet");
    IM_CHECK(sheet != nullptr);
    const float page_pt_w = g_app->layout().pages[0].width_pt;
    const float expected =
        std::clamp((sheet->Size.x - 48.0f) / page_pt_w, ui::EditorState::kMinZoom, ui::EditorState::kMaxZoom);
    // Allow small tolerance for vertical scrollbar width when it appears/disappears.
    IM_CHECK_LT(std::abs(ed.zoom - expected), 0.06f);

    // View menu item triggers the same fit-width calculation.
    ed.zoom = 0.6f;
    ctx->ItemClick("##HeaderBar/View");
    ctx->Yield(2);
    ctx->ItemClick("//$FOCUSED/Fit Sheet to Width");
    ctx->Yield(3);
    IM_CHECK_LT(std::abs(ed.zoom - expected), 0.06f);

    // Ctrl+9 also works while typing in the Source panel, and types nothing there.
    set_mode(ctx, ui::EditorMode::Studio);
    ed.zoom = 0.6f;
    const std::string before = ed.takt_source;
    ctx->ItemClick("//Source (.takt)/##TaktSource/##Input");
    IM_CHECK(ed.source_editor_focused);
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_9);
    ctx->Yield(3);
    IM_CHECK_GT(ed.zoom, 0.6f + 0.1f);
    IM_CHECK(ed.takt_source == before);
    ctx->KeyPress(ImGuiKey_Escape);
    ctx->Yield();
}

// The embedded icon PNGs decode (the offscreen driver itself has no window icons).
void test_window_icon(ImGuiTestContext* /*ctx*/)
{
    IM_CHECK(g_app->window_icon_set());
}

// Mouse events arrive in window coordinates and are converted to UI units.
void test_mouse_event_scaling(ImGuiTestContext* /*ctx*/)
{
    SDL_Event motion{};
    motion.type = SDL_EVENT_MOUSE_MOTION;
    motion.motion.x = 300.0f;
    motion.motion.y = 120.0f;
    motion.motion.xrel = 4.0f;
    ui::detail::scale_mouse_event(motion, 0.5f);
    IM_CHECK_EQ(motion.motion.x, 150.0f);
    IM_CHECK_EQ(motion.motion.y, 60.0f);
    IM_CHECK_EQ(motion.motion.xrel, 2.0f);

    SDL_Event button{};
    button.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    button.button.x = 90.0f;
    button.button.y = 30.0f;
    ui::detail::scale_mouse_event(button, 1.0f / 1.5f);
    IM_CHECK_LT(std::abs(button.button.x - 60.0f), 0.001f);
    IM_CHECK_LT(std::abs(button.button.y - 20.0f), 0.001f);

    SDL_Event wheel{};
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.y = 1.0f;
    wheel.wheel.mouse_x = 50.0f;
    ui::detail::scale_mouse_event(wheel, 0.5f);
    IM_CHECK_EQ(wheel.wheel.y, 1.0f); // the scroll amount is not a coordinate
    IM_CHECK_EQ(wheel.wheel.mouse_x, 25.0f);

    SDL_Event key{};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.key = SDLK_A;
    ui::detail::scale_mouse_event(key, 0.5f);
    IM_CHECK_EQ(key.key.key, SDLK_A);
}

// The Source panel's single toolbar row: syntax reference popover, and a click on the error status
// scrolls the editor to the error.
void test_source_toolbar(ImGuiTestContext* ctx)
{
    set_mode(ctx, ui::EditorMode::Studio);
    ui::EditorState& ed = editor();

    ctx->SetRef("Source (.takt)");
    ctx->ItemClick("?");
    ctx->Yield();
    const ImGuiWindow* popup = ImGui::GetCurrentContext()->NavWindow;
    IM_CHECK(popup != nullptr && (popup->Flags & ImGuiWindowFlags_Popup) != 0);
    IM_CHECK(ImGui::IsPopupOpen("##SyntaxReference", ImGuiPopupFlags_AnyPopupId) || popup->WasActive);
    ctx->PopupCloseAll();
    ctx->Yield();
    IM_CHECK(ImGui::GetCurrentContext()->OpenPopupStack.empty());

    // Valid text: no clickable status.
    load_source(ctx, kTestScore);
    IM_CHECK(ctx->ItemInfo("##SourceStatus", ImGuiTestOpFlags_NoError).ID == 0);

    // An error far down: the status names it, and clicking it scrolls there.
    std::string text = kTestScore;
    for (int i = 0; i < 80; ++i)
    {
        text += "// filler line " + std::to_string(i) + "\n";
    }
    text += "| C4/4 D4/4 E4/4 H9/4 |\n";
    load_source(ctx, text);
    IM_CHECK(!ed.source_errors.empty());
    IM_CHECK_GT(ed.source_errors.front().line, 80);
    ctx->MouseMove("//Source (.takt)/##TaktSource/##Input");
    const ImGuiWindow* text_window = ImGui::GetCurrentContext()->HoveredWindow;
    IM_CHECK(text_window != nullptr && text_window->ScrollMax.y > 0.0f);
    IM_CHECK_EQ(text_window->Scroll.y, 0.0f);
    ctx->ItemClick("##SourceStatus");
    ctx->Yield(2);
    IM_CHECK_GT(text_window->Scroll.y, 0.0f);
}

// Syntax colors stay readable on the editor background: WCAG AA text contrast in both themes.
void test_syntax_contrast(ImGuiTestContext* ctx)
{
    IM_UNUSED(ctx);
    auto channel = [](float v)
    {
        return v <= 0.03928f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
    };
    auto luminance_of = [&](ImVec4 c)
    {
        return 0.2126f * channel(c.x) + 0.7152f * channel(c.y) + 0.0722f * channel(c.z);
    };
    for (const ui::ThemeMode theme : {ui::ThemeMode::Light, ui::ThemeMode::Dark})
    {
        const float bg = luminance_of(ui::get_palette(theme).surface_alt);
        for (int k = 0; k <= static_cast<int>(TokenKind::Error); ++k)
        {
            const float fg =
                luminance_of(ImGui::ColorConvertU32ToFloat4(ui::token_color(static_cast<TokenKind>(k), theme)));
            const float contrast = (std::max(fg, bg) + 0.05f) / (std::min(fg, bg) + 0.05f);
            ctx->LogInfo("theme %d token %d contrast %.2f", static_cast<int>(theme), k, contrast);
            IM_CHECK_GE(contrast, 4.5f);
        }
    }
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
    add(engine, "scroll_while_playing", test_scroll_while_playing);
    add(engine, "remove_accidental", test_remove_accidental);
    add(engine, "edit_buttons", test_edit_buttons);
    add(engine, "source_panel_tools", test_source_panel_tools);
    add(engine, "source_typing_undo", test_source_typing_undo);
    add(engine, "title_field_undo", test_title_field_undo);
    add(engine, "source_font_size", test_source_font_size);
    add(engine, "source_toolbar", test_source_toolbar);
    add(engine, "syntax_contrast", test_syntax_contrast);
    add(engine, "file_menu_new_score", test_file_menu_new_score);
    add(engine, "view_menu", test_view_menu);
    add(engine, "layout_fits", test_layout_fits);
    add(engine, "settings_saved", test_settings_saved);
    add(engine, "mouse_event_scaling", test_mouse_event_scaling);
    add(engine, "frame_fills_window", test_frame_fills_window);
    add(engine, "sheet_zoom_and_fit_width", test_sheet_zoom_and_fit_width);
    add(engine, "window_icon", test_window_icon);
}

} // namespace takt::gui_tests
