#ifndef FATXGUI_QT_DESKTOP_HPP_
#define FATXGUI_QT_DESKTOP_HPP_

// What the desktop does with files and folders: the trash, opening them with
// their program, a text editor, and running as root

#include <filesystem>
#include <string>
#include <vector>

class QWidget;

namespace fatxgui
{

// Moves them to the trash; where there is none, asks before deleting them
// for good. False if not all of them went.
bool trash_files(QWidget *owner, const std::vector<std::filesystem::path> &paths);
// With the program the desktop uses for it (a folder: the file manager)
void open_with_desktop(const std::filesystem::path &path);
// In the desktop's text editor, whatever kind of file it is
void edit_as_text(QWidget *owner, const std::filesystem::path &path);
// Name, type, size, dates and permissions, a line each
std::vector<std::string> describe_pc_file(const std::filesystem::path &path);

bool is_root();
// Drives need root: says how to get it. True if the user wants to look for
// the drives this user can read anyway.
bool explain_root(QWidget *owner);

} // namespace fatxgui

#endif // FATXGUI_QT_DESKTOP_HPP_
