#include "file_dialogs.hpp"

#include <string_view>

namespace takt::ui
{

std::filesystem::path utf8_to_path(const std::string& utf8)
{
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

std::string path_to_utf8(const std::filesystem::path& path)
{
    const std::u8string u8 = path.u8string();
    return std::string(u8.begin(), u8.end());
}

std::string parent_folder(const std::string& file_path)
{
    std::error_code ec;
    const std::filesystem::path abs = std::filesystem::absolute(utf8_to_path(file_path), ec);
    return ec ? std::string() : path_to_utf8(abs.parent_path());
}

std::filesystem::path dialog_start_dir(const std::string& remembered)
{
    if (!remembered.empty())
    {
        return utf8_to_path(remembered);
    }
    std::error_code ec;
    return std::filesystem::current_path(ec);
}

std::string folder_location(const std::filesystem::path& dir)
{
    std::string s = path_to_utf8(dir);
    if (!s.empty() && s.back() != '/' && s.back() != '\\')
    {
        s += static_cast<char>(std::filesystem::path::preferred_separator);
    }
    return s;
}

std::string file_name_from_title(const std::string& title)
{
    std::string name;
    for (char c : title)
    {
        const bool invalid =
            std::string_view("/\\:*?\"<>|").find(c) != std::string_view::npos || static_cast<unsigned char>(c) < 0x20;
        name += invalid ? '_' : c;
    }
    return name.empty() ? "Untitled" : name;
}

std::string save_as_location(const std::string& current_file, const std::string& title,
                             const std::filesystem::path& start_dir)
{
    if (!current_file.empty())
    {
        std::error_code ec;
        const std::filesystem::path abs = std::filesystem::absolute(utf8_to_path(current_file), ec);
        return ec ? current_file : path_to_utf8(abs);
    }
    return path_to_utf8(start_dir / utf8_to_path(file_name_from_title(title) + ".takt"));
}

std::string export_location(const std::string& export_path, const std::string& current_file,
                            const std::filesystem::path& start_dir)
{
    const std::filesystem::path target = utf8_to_path(export_path);
    if (target.is_absolute())
    {
        return export_path;
    }
    std::filesystem::path name = target.filename();
    if (!current_file.empty())
    {
        name = utf8_to_path(current_file).stem();
        name += target.extension(); // "a.b.takt" exports as "a.b.pdf"
    }
    return path_to_utf8(start_dir / name);
}

bool PendingDialogQueue::any_pending()
{
    std::lock_guard<std::mutex> lk(mu);
    return open.ready || save.ready || export_target.ready;
}

void PendingDialogQueue::store(PendingPath PendingDialogQueue::* slot, const char* const* filelist)
{
    if (!filelist || !filelist[0] || filelist[0][0] == '\0')
    {
        return; // error or cancel
    }
    std::lock_guard<std::mutex> lk(mu);
    (this->*slot).path = filelist[0];
    (this->*slot).ready = true;
}

} // namespace takt::ui
