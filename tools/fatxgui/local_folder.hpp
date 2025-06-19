#ifndef FATXGUI_LOCAL_FOLDER_HPP_
#define FATXGUI_LOCAL_FOLDER_HPP_

// The PC's drives and folders, for the browser's left pane

#include <stdint.h>
#include <filesystem>
#include <string>
#include <vector>

namespace fatxgui
{

// A file name as the system keeps it: UTF-16 on Windows, bytes on Linux
using LocalName = std::filesystem::path::string_type;

struct LocalEntry
{
    LocalName name;
    bool directory;
    uint64_t size;
    uint64_t modified; // A FILETIME count (see platform.hpp), 0 if unknown
};

enum LocalDriveType
{
    LOCAL_DRIVE_FIXED,
    LOCAL_DRIVE_REMOVABLE,
    LOCAL_DRIVE_NETWORK,
    LOCAL_DRIVE_OPTICAL,
    LOCAL_DRIVE_RAM_DISK,
    LOCAL_DRIVE_HOME, // Linux: the home folder, listed first
    LOCAL_DRIVE_OTHER
};

// A drive on Windows; on Linux the home folder, the root and the mounted
// file systems where users keep their files
struct LocalDrive
{
    LocalName root; // "C:\", "/", "/media/me/STICK"
    std::string label;
    LocalDriveType type;
    bool ready; // False for an empty card reader or DVD drive
    uint64_t total_bytes;
    uint64_t free_bytes;
};

// Folders first, then by name, ignoring case. False, with the reason, if the
// folder can't be read.
bool list_local_folder(const std::filesystem::path &folder, std::vector<LocalEntry> *entries, std::string *error);
std::vector<LocalDrive> list_local_drives();

// "2026-11-15 13:05", in local time; "" if unset
std::string local_time_text(uint64_t file_time);
// "C:  System  (fixed, 120.50 GB free of 931.51 GB)"
std::string local_drive_text(const LocalDrive &drive);

} // namespace fatxgui

#endif // FATXGUI_LOCAL_FOLDER_HPP_
