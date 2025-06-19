#ifndef FATXGUI_WINDOWS_SHELL_HPP_
#define FATXGUI_WINDOWS_SHELL_HPP_

// Windows dialogs for files and folders, what Explorer does with them, and
// running as administrator

#include <windows.h>
#include <shellapi.h>

#include <filesystem>
#include <string>
#include <vector>

namespace fatxgui
{

// path: the suggested one, then the chosen one. False if cancelled.
bool pick_file(HWND owner, bool save, std::wstring *path);
bool pick_folder(HWND owner, std::wstring *path);

// Moves them to the Recycle Bin, warning first where there is none. False if
// not all of them went.
bool recycle_files(HWND owner, const std::vector<std::filesystem::path> &paths);
// With the program Windows uses for it
void open_file(HWND owner, const std::filesystem::path &path);
void edit_in_notepad(HWND owner, const std::filesystem::path &path);
// Explorer's Properties window
void show_properties(HWND owner, const std::filesystem::path &path);

// Files dropped from Explorer reach the window, also when this runs as
// administrator and Explorer doesn't
void accept_dropped_files(HWND window);
// The same for a control, whose drops go to its parent as WM_DROPFILES
void forward_dropped_files(HWND control);
// What WM_DROPFILES brought, however long the paths; finishes the drop
std::vector<std::filesystem::path> dropped_files(HDROP drop);

bool is_elevated();
// Starts it again as administrator, and closes this window if that worked
void restart_elevated(HWND window);

} // namespace fatxgui

#endif // FATXGUI_WINDOWS_SHELL_HPP_
