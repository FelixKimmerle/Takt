#include "settings.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <system_error>

namespace takt::ui
{
namespace
{

std::string_view trim(std::string_view s)
{
    const auto first = s.find_first_not_of(" \t\r");
    if (first == std::string_view::npos)
    {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r");
    return s.substr(first, last - first + 1);
}

bool parse_bool(std::string_view v, bool& out)
{
    if (v == "true" || v == "on" || v == "yes" || v == "1")
    {
        out = true;
        return true;
    }
    if (v == "false" || v == "off" || v == "no" || v == "0")
    {
        out = false;
        return true;
    }
    return false;
}

// Accepts a number within [lo, hi]; anything else (garbage, NaN, out of range) is ignored.
void parse_number(std::string_view v, float lo, float hi, float& out)
{
    const std::string str(v);
    char* end = nullptr;
    const float value = std::strtof(str.c_str(), &end);
    if (!str.empty() && end == str.c_str() + str.size() && std::isfinite(value))
    {
        out = std::clamp(value, lo, hi);
    }
}

const char* bool_text(bool b)
{
    return b ? "true" : "false";
}

#ifdef _WIN32
std::filesystem::path env_path(const wchar_t* name)
{
    const wchar_t* v = _wgetenv(name); // wide: user folders may contain any character
    return (v && *v) ? std::filesystem::path(v) : std::filesystem::path();
}
#else
std::filesystem::path env_path(const char* name)
{
    const char* v = std::getenv(name);
    return (v && *v) ? std::filesystem::path(v) : std::filesystem::path();
}
#endif

} // namespace

Settings parse_settings(std::string_view text)
{
    Settings s;
    while (!text.empty())
    {
        const auto nl = text.find('\n');
        const std::string_view line = trim(text.substr(0, nl));
        text = nl == std::string_view::npos ? std::string_view() : text.substr(nl + 1);
        const auto eq = line.find('=');
        if (line.empty() || line.front() == '#' || line.front() == ';' || eq == std::string_view::npos)
        {
            continue;
        }
        const std::string_view key = trim(line.substr(0, eq));
        const std::string_view value = trim(line.substr(eq + 1));
        if (key == "theme")
        {
            if (value == "dark")
            {
                s.theme = ThemeMode::Dark;
            }
            else if (value == "light")
            {
                s.theme = ThemeMode::Light;
            }
        }
        else if (key == "dark_paper")
        {
            parse_bool(value, s.dark_paper);
        }
        else if (key == "ui_size")
        {
            float percent = s.ui_size * 100.0f;
            parse_number(value, kMinUiSize * 100.0f, kMaxUiSize * 100.0f, percent);
            s.ui_size = percent / 100.0f;
        }
        else if (key == "source_font_px")
        {
            parse_number(value, kMinSourceFontPx, kMaxSourceFontPx, s.source_font_px);
            s.source_font_px = std::round(s.source_font_px);
        }
        else if (key == "vsync")
        {
            parse_bool(value, s.vsync);
        }
        else if (key == "power_save_idle")
        {
            parse_bool(value, s.power_save_idle);
        }
        else if (key == "live_file_reload")
        {
            parse_bool(value, s.live_file_reload);
        }
    }
    return s;
}

std::string serialize_settings(const Settings& s)
{
    std::ostringstream out;
    out << "# Takt settings, written by the editor. Unknown lines are ignored.\n";
    out << "theme = " << (s.theme == ThemeMode::Dark ? "dark" : "light") << "\n";
    out << "dark_paper = " << bool_text(s.dark_paper) << "\n";
    out << "# Size of the whole interface in percent, on top of the operating system's display scale.\n";
    out << "ui_size = " << std::lround(s.ui_size * 100.0f) << "\n";
    out << "source_font_px = " << std::lround(s.source_font_px) << "\n";
    out << "vsync = " << bool_text(s.vsync) << "\n";
    out << "power_save_idle = " << bool_text(s.power_save_idle) << "\n";
    out << "live_file_reload = " << bool_text(s.live_file_reload) << "\n";
    return out.str();
}

std::filesystem::path default_settings_path()
{
#if defined(_WIN32)
    const std::filesystem::path base = env_path(L"APPDATA");
    return base.empty() ? base : base / "Takt" / "settings.ini";
#elif defined(__APPLE__)
    const std::filesystem::path home = env_path("HOME");
    return home.empty() ? home : home / "Library" / "Application Support" / "Takt" / "settings.ini";
#else
    std::filesystem::path base = env_path("XDG_CONFIG_HOME");
    if (base.empty() || base.is_relative()) // the XDG spec says to ignore relative paths
    {
        const std::filesystem::path home = env_path("HOME");
        if (home.empty())
        {
            return {};
        }
        base = home / ".config";
    }
    return base / "takt" / "settings.ini";
#endif
}

Settings load_settings(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
    {
        return Settings{};
    }
    std::ostringstream buf;
    buf << in.rdbuf();
    return parse_settings(buf.str());
}

bool save_settings(const std::filesystem::path& path, const Settings& settings)
{
    std::error_code ec;
    if (path.has_parent_path())
    {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out)
        {
            return false;
        }
        out << serialize_settings(settings);
        if (!out.flush())
        {
            return false;
        }
    }
    std::filesystem::rename(tmp, path, ec); // replaces an existing file, also on Windows
    if (ec)
    {
        std::filesystem::remove(tmp, ec);
        return false;
    }
    return true;
}

} // namespace takt::ui
