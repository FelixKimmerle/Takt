#pragma once

// User settings that survive a restart: a small `key = value` text file in the per-user config
// folder. Parsing is forgiving: unknown keys, bad values and missing lines keep their defaults, so
// an old or hand-edited file never stops the editor from starting.

#include "theme.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace takt::ui
{

// UI size factor on top of the monitor's scale (1.0 = what the operating system asks for).
inline constexpr float kMinUiSize = 0.75f;
inline constexpr float kMaxUiSize = 2.5f;
// The layout is made for windows of at least this many UI units; the UI size is limited so the
// window can stay that large on the current screen.
inline constexpr float kMinUiW = 1024.0f;
inline constexpr float kMinUiH = 600.0f;
// Source panel font size range (logical pixels).
inline constexpr float kMinSourceFontPx = 8.0f;
inline constexpr float kMaxSourceFontPx = 32.0f;

struct Settings
{
    ThemeMode theme = ThemeMode::Light;
    bool dark_paper = false;
    float ui_size = 1.0f;
    float source_font_px = kMonoFontPx;
    bool vsync = true;
    bool power_save_idle = true;
    bool live_file_reload = true;

    bool operator==(const Settings&) const = default;
};

Settings parse_settings(std::string_view text);
std::string serialize_settings(const Settings& settings);

// Linux/BSD: $XDG_CONFIG_HOME/takt/settings.ini (default ~/.config), Windows: %APPDATA%\Takt\,
// macOS: ~/Library/Application Support/Takt/. Empty when no home folder is known.
std::filesystem::path default_settings_path();

// Defaults when the file is missing or unreadable.
Settings load_settings(const std::filesystem::path& path);
// Creates the folder if needed and replaces the file atomically (write + rename). False on failure.
bool save_settings(const std::filesystem::path& path, const Settings& settings);

} // namespace takt::ui
