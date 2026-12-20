#pragma once

// File dialog support without SDL: where native dialogs start, and the queue that carries their
// results from the dialog thread to the main loop. Paths are UTF-8 strings (what SDL uses).

#include <filesystem>
#include <mutex>
#include <string>

namespace takt::ui
{

// std::filesystem reads std::string as the native narrow encoding (the ANSI code page on
// Windows), but SDL hands out and expects UTF-8. These convert explicitly.
std::filesystem::path utf8_to_path(const std::string& utf8);
std::string path_to_utf8(const std::filesystem::path& path);

// Absolute folder containing `file_path` (UTF-8), or "" if it cannot be resolved.
std::string parent_folder(const std::string& file_path);

// The folder dialogs start in: `remembered` if set, else the working directory.
std::filesystem::path dialog_start_dir(const std::string& remembered);

// SDL's `default_location` means "start in this folder" when it ends with a separator and "start in
// its folder with this file name suggested" otherwise (on every platform).
std::string folder_location(const std::filesystem::path& dir);

// File name for a new score: its title with characters that are invalid in file names replaced.
std::string file_name_from_title(const std::string& title);

// Save As suggestion: the current file, or "<title>.takt" in `start_dir` for a new score.
std::string save_as_location(const std::string& current_file, const std::string& title,
                             const std::filesystem::path& start_dir);

// Absolute export target. An absolute `export_path` is kept; a relative one (the default
// "score.pdf") goes into `start_dir`, named after the open file when there is one.
std::string export_location(const std::string& export_path, const std::string& current_file,
                            const std::filesystem::path& start_dir);

// A path chosen in a native dialog.
struct PendingPath
{
    bool ready = false;
    std::string path;
};

// Native dialog callbacks run on another thread; results wait here for the main loop.
struct PendingDialogQueue
{
    std::mutex mu;
    PendingPath open;
    PendingPath save;
    PendingPath export_target;

    bool any_pending();

    // Stores a dialog result (SDL_DialogFileCallback's `filelist`) in `slot`. The list is NULL on
    // error and {NULL} on cancel; SDL's zenity backend reports a cancel as {""}. Only a real path
    // is stored.
    void store(PendingPath PendingDialogQueue::* slot, const char* const* filelist);
};

} // namespace takt::ui
