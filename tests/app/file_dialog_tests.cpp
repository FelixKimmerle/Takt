// Where native file dialogs start, and how their results (including cancels) reach the editor.

#include "file_dialogs.hpp"
#include "test_support.hpp"

#include <string>

namespace
{

using namespace takt::ui;
using takt::test::check;

// An absolute folder with a space and non-ASCII characters (only used as a string, never created).
std::filesystem::path start_dir()
{
    return std::filesystem::temp_directory_path() / utf8_to_path("my scores ü 日本");
}

std::string in_start_dir(const std::string& name)
{
    return path_to_utf8(start_dir() / utf8_to_path(name));
}

} // namespace

TAKT_TEST(utf8_paths_roundtrip)
{
    for (const std::string s : {"plain.takt", "Grüße/Lied.takt", "日本/曲.takt", "with space/a b.takt"})
    {
        check(path_to_utf8(utf8_to_path(s)) == s, "UTF-8 path round-trips: " + s);
    }
}

TAKT_TEST(dialog_start_locations)
{
    // Folders end with a separator (SDL: "start in this folder"), exactly once.
    const std::string folder = folder_location(start_dir());
    check(folder.back() == '/' || folder.back() == '\\', "folder location ends with a separator");
    check(folder_location(utf8_to_path(folder)) == folder, "a trailing separator is not doubled");
    check(dialog_start_dir(path_to_utf8(start_dir())) == start_dir(), "remembered folder is used");
    check(dialog_start_dir("").is_absolute(), "without a remembered folder the working directory is used");
    check(parent_folder(in_start_dir("song.takt")) == path_to_utf8(start_dir()), "parent folder of a file");

    // Save As: the current file, or "<title>.takt" in the start folder.
    const std::string current = in_start_dir("old.takt");
    check(save_as_location(current, "Ignored", start_dir()) == current, "Save As suggests the current file");
    check(save_as_location("", "Ode to Joy", start_dir()) == in_start_dir("Ode to Joy.takt"),
          "Save As suggests the title for a new score");
    check(save_as_location("", "A/B: C?", start_dir()) == in_start_dir("A_B_ C_.takt"),
          "invalid file name characters are replaced");
    check(save_as_location("", "", start_dir()) == in_start_dir("Untitled.takt"), "empty title");
    check(save_as_location("", "Grüße", start_dir()) == in_start_dir("Grüße.takt"), "non-ASCII title is kept");

    // Export: next to the score, named after it, with the export format's extension.
    check(export_location("score.pdf", "", start_dir()) == in_start_dir("score.pdf"), "unsaved score exports");
    check(export_location("score.pdf", current, start_dir()) == in_start_dir("old.pdf"), "named after the score");
    check(export_location("score.png", in_start_dir("a.b.takt"), start_dir()) == in_start_dir("a.b.png"),
          "dots in the score name are kept");
    const std::string chosen = in_start_dir("elsewhere/out.svg");
    check(export_location(chosen, current, start_dir()) == chosen, "an absolute export path is kept");
}

TAKT_TEST(dialog_results_ignore_cancel_and_errors)
{
    PendingDialogQueue queue;
    queue.store(&PendingDialogQueue::open, nullptr); // error
    const char* const cancelled[] = {nullptr};
    queue.store(&PendingDialogQueue::open, cancelled);
    const char* const zenity_cancel[] = {"", nullptr};
    queue.store(&PendingDialogQueue::save, zenity_cancel);
    check(!queue.any_pending(), "errors and cancels are ignored");

    const char* const chosen[] = {"/tmp/song.takt", "/tmp/other.takt", nullptr};
    queue.store(&PendingDialogQueue::export_target, chosen);
    check(queue.any_pending() && queue.export_target.ready && queue.export_target.path == "/tmp/song.takt",
          "the first chosen path is stored in its slot");
    check(!queue.open.ready && !queue.save.ready, "other slots stay empty");
}
