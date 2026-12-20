// The settings file: what is written reads back the same, and broken or foreign content never stops
// the editor from starting (unknown keys, bad values and missing lines keep their defaults).

#include "editor_state.hpp"
#include "file_dialogs.hpp"
#include "settings.hpp"
#include "test_support.hpp"

#include <cstdlib>
#include <fstream>
#include <string>

namespace
{

using namespace takt::ui;
using takt::test::check;

Settings non_default_settings()
{
    Settings s;
    s.theme = ThemeMode::Dark;
    s.dark_paper = true;
    s.ui_size = 1.25f;
    s.source_font_px = 18.0f;
    s.vsync = false;
    s.power_save_idle = false;
    s.live_file_reload = false;
    return s;
}

} // namespace

TAKT_TEST(settings_roundtrip)
{
    check(parse_settings(serialize_settings(Settings{})) == Settings{}, "defaults read back unchanged");
    const Settings s = non_default_settings();
    check(parse_settings(serialize_settings(s)) == s, "every field reads back unchanged");
    check(parse_settings("") == Settings{}, "an empty file means defaults");
}

TAKT_TEST(settings_tolerate_bad_input)
{
    const Settings parsed = parse_settings("# comment\n"
                                           "; also a comment\n"
                                           "unknown_key = 5\n"
                                           "no equals sign here\n"
                                           "theme = purple\n"       // unknown value: default
                                           "dark_paper = maybe\n"   // unknown value: default
                                           "ui_size = huge\n"       // not a number: default
                                           "source_font_px = 1e9\n" // clamped to the maximum
                                           "vsync=off\r\n"          // CRLF, no spaces
                                           "   power_save_idle   =   no   \n"
                                           "live_file_reload = 1"); // no final newline
    check(parsed.theme == ThemeMode::Light, "unknown theme keeps the default");
    check(!parsed.dark_paper, "unknown bool keeps the default");
    check(parsed.ui_size == 1.0f, "non-number keeps the default");
    check(parsed.source_font_px == kMaxSourceFontPx, "too large a font size is clamped");
    check(!parsed.vsync, "off, CRLF and no spaces");
    check(!parsed.power_save_idle, "surrounding spaces are ignored");
    check(parsed.live_file_reload, "1 is true, last line without newline");

    check(parse_settings("ui_size = 10").ui_size == kMinUiSize, "UI size below 75 % is clamped");
    check(parse_settings("ui_size = 999").ui_size == kMaxUiSize, "UI size above 250 % is clamped");
    check(parse_settings("ui_size = 150").ui_size == 1.5f, "UI size is written in percent");
    check(parse_settings("ui_size = nan").ui_size == 1.0f, "NaN is ignored");
    check(parse_settings("source_font_px = 15.6").source_font_px == 16.0f, "font size is a whole pixel count");
    check(parse_settings("theme = dark\ntheme = light").theme == ThemeMode::Light, "the last line wins");
}

TAKT_TEST(settings_file_save_and_load)
{
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / utf8_to_path("takt-settings-test ü");
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    const std::filesystem::path path = dir / "nested" / "settings.ini";

    check(load_settings(path) == Settings{}, "a missing file means defaults");
    const Settings s = non_default_settings();
    check(save_settings(path, s), "saving creates the folders");
    check(load_settings(path) == s, "what was saved loads back");
    check(!std::filesystem::exists(std::filesystem::path(path) += ".tmp"), "no temporary file is left behind");

    Settings changed = s;
    changed.theme = ThemeMode::Light;
    check(save_settings(path, changed), "saving over an existing file");
    check(load_settings(path) == changed, "the file was replaced");

    check(!save_settings(dir / "nested" / "settings.ini" / "not-a-folder.ini", s),
          "saving below a file fails instead of throwing");
    std::filesystem::remove_all(dir, ec);
}

TAKT_TEST(settings_default_path)
{
    const std::filesystem::path path = default_settings_path();
    check(!path.empty(), "a settings path exists on this machine");
    check(path.filename() == "settings.ini", "the file is settings.ini");
    check(path.is_absolute(), "the path is absolute");
#if !defined(_WIN32) && !defined(__APPLE__)
    // XDG: an absolute XDG_CONFIG_HOME is used, a relative one is ignored.
    const char* old = std::getenv("XDG_CONFIG_HOME");
    const std::string saved = old ? old : "";
    setenv("XDG_CONFIG_HOME", "/tmp/xdg-test", 1);
    check(default_settings_path() == std::filesystem::path("/tmp/xdg-test/takt/settings.ini"), "XDG_CONFIG_HOME");
    setenv("XDG_CONFIG_HOME", "relative/dir", 1);
    check(default_settings_path().is_absolute(), "a relative XDG_CONFIG_HOME is ignored");
    if (old)
    {
        setenv("XDG_CONFIG_HOME", saved.c_str(), 1);
    }
    else
    {
        unsetenv("XDG_CONFIG_HOME");
    }
#endif
}

TAKT_TEST(ui_size_steps)
{
    EditorState ed;
    check(ed.ui_size == 1.0f, "starts at 100 %");
    ed.change_ui_size(1);
    check(ed.ui_size == 1.1f, "100 % -> 110 %");
    ed.change_ui_size(-1);
    ed.change_ui_size(-1);
    check(ed.ui_size == 0.9f, "-> 90 %");
    for (int i = 0; i < 20; ++i)
    {
        ed.change_ui_size(-1);
    }
    check(ed.ui_size == kMinUiSize, "stops at 75 %");
    for (int i = 0; i < 20; ++i)
    {
        ed.change_ui_size(1);
    }
    check(ed.ui_size == kMaxUiSize, "stops at 250 %");
    ed.change_ui_size(0);
    check(ed.ui_size == 1.0f, "0 resets");

    ed.max_ui_size = 1.6f; // a small screen
    for (int i = 0; i < 20; ++i)
    {
        ed.change_ui_size(1);
    }
    check(ed.ui_size == 1.5f, "the largest preset that fits the screen");
    ed.ui_size = 1.3f; // hand-edited settings file
    ed.change_ui_size(1);
    check(ed.ui_size == 1.5f, "an odd size goes to the next preset");
    ed.ui_size = 1.3f;
    ed.change_ui_size(-1);
    check(ed.ui_size == 1.25f, "and to the previous one");
}
