// See local_folder.hpp

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

#include "local_folder.hpp"

#include <algorithm>
#include <stdio.h>
#include <string.h>

#ifndef _WIN32
#include <errno.h>
#include <fstream>
#include <set>
#include <stdlib.h>
#include <strings.h>
#include <sys/stat.h>
#endif

#include "platform.hpp"
#include "text.hpp"

namespace fatxgui
{

namespace fs = std::filesystem;

namespace
{

bool listed_before(const LocalEntry &a, const LocalEntry &b)
{
    if (a.directory != b.directory)
    {
        return a.directory;
    }
#ifdef _WIN32
    return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
#else
    const int order = strcasecmp(a.name.c_str(), b.name.c_str());
    return order != 0 ? order < 0 : a.name < b.name;
#endif
}

const char *drive_type_name(LocalDriveType type)
{
    switch (type)
    {
    case LOCAL_DRIVE_FIXED:
        return "fixed";
    case LOCAL_DRIVE_REMOVABLE:
        return "removable";
    case LOCAL_DRIVE_NETWORK:
        return "network";
    case LOCAL_DRIVE_OPTICAL:
        return "optical";
    case LOCAL_DRIVE_RAM_DISK:
        return "RAM disk";
    case LOCAL_DRIVE_HOME:
        return "home";
    default:
        return "drive";
    }
}

#ifdef _WIN32

bool is_dot_entry(const wchar_t *name)
{
    return wcscmp(name, L".") == 0 || wcscmp(name, L"..") == 0;
}

std::wstring with_trailing_slash(const std::wstring &folder)
{
    return (!folder.empty() && folder.back() != L'\\') ? folder + L"\\" : folder;
}

LocalDriveType drive_type(UINT type)
{
    switch (type)
    {
    case DRIVE_FIXED:
        return LOCAL_DRIVE_FIXED;
    case DRIVE_REMOVABLE:
        return LOCAL_DRIVE_REMOVABLE;
    case DRIVE_REMOTE:
        return LOCAL_DRIVE_NETWORK;
    case DRIVE_CDROM:
        return LOCAL_DRIVE_OPTICAL;
    case DRIVE_RAMDISK:
        return LOCAL_DRIVE_RAM_DISK;
    default:
        return LOCAL_DRIVE_OTHER;
    }
}

#else

// Where users keep files: the root, and file systems mounted below these
const char *const MOUNT_PLACES[] = {"/media/", "/mnt/", "/run/media/"};

bool is_user_mount(const std::string &target)
{
    for (const char *place : MOUNT_PLACES)
    {
        if (target.rfind(place, 0) == 0)
        {
            return true;
        }
    }
    return false;
}

// The octal escapes /proc/mounts uses for spaces and the like
std::string unescaped(const std::string &text)
{
    std::string out;
    for (size_t i = 0; i < text.size(); i++)
    {
        if (text[i] == '\\' && i + 3 < text.size() && text[i + 1] >= '0' && text[i + 1] <= '7')
        {
            out += (char)strtol(text.substr(i + 1, 3).c_str(), nullptr, 8);
            i += 3;
            continue;
        }
        out += text[i];
    }
    return out;
}

LocalDriveType mount_type(const std::string &source, const std::string &type)
{
    if (type == "nfs" || type == "nfs4" || type == "cifs" || type == "smb3" || type == "sshfs" || type == "fuse.sshfs")
    {
        return LOCAL_DRIVE_NETWORK;
    }
    if (type == "iso9660" || type == "udf")
    {
        return LOCAL_DRIVE_OPTICAL;
    }
    if (type == "tmpfs" || type == "ramfs")
    {
        return LOCAL_DRIVE_RAM_DISK;
    }
    // /dev/sdb1 -> /sys/class/block/sdb1/../removable
    std::error_code error;
    const fs::path device = fs::canonical(source, error);
    if (!error)
    {
        const fs::path block = fs::path("/sys/class/block") / device.filename();
        std::ifstream removable(fs::exists(block / "partition", error) ? fs::canonical(block, error).parent_path() / "removable" : block / "removable");
        std::string flag;
        if (std::getline(removable, flag) && flag == "1")
        {
            return LOCAL_DRIVE_REMOVABLE;
        }
    }
    return LOCAL_DRIVE_FIXED;
}

LocalDrive local_drive(const std::string &root, const std::string &label, LocalDriveType type)
{
    LocalDrive drive;
    drive.root = root;
    drive.label = label;
    drive.type = type;
    std::error_code error;
    const fs::space_info space = fs::space(root, error);
    drive.ready = !error;
    drive.total_bytes = error ? 0 : space.capacity;
    drive.free_bytes = error ? 0 : space.available;
    return drive;
}

#endif

} // namespace

bool list_local_folder(const fs::path &folder, std::vector<LocalEntry> *entries, std::string *error)
{
    entries->clear();
#ifdef _WIN32
    WIN32_FIND_DATAW found;
    const std::wstring pattern = with_trailing_slash(folder.wstring()) + L"*";
    HANDLE search = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &found, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
    if (search == INVALID_HANDLE_VALUE)
    {
        const DWORD code = GetLastError();
        if (code == ERROR_FILE_NOT_FOUND)
        {
            return true; // Empty, e.g. a drive's root with nothing on it
        }
        *error = code == ERROR_ACCESS_DENIED ? "Access denied." : format("Can't read it (error %lu).", code);
        return false;
    }
    do
    {
        if (is_dot_entry(found.cFileName))
        {
            continue;
        }
        LocalEntry entry;
        entry.name = found.cFileName;
        entry.directory = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        entry.size = entry.directory ? 0 : ((uint64_t)found.nFileSizeHigh << 32 | found.nFileSizeLow);
        entry.modified = (uint64_t)found.ftLastWriteTime.dwHighDateTime << 32 | found.ftLastWriteTime.dwLowDateTime;
        entries->push_back(entry);
    } while (FindNextFileW(search, &found));
    FindClose(search);
#else
    std::error_code code;
    fs::directory_iterator items(folder, code);
    if (code)
    {
        *error = (code.value() == EACCES || code.value() == EPERM) ? "Access denied." : "Can't read it (" + code.message() + ").";
        return false;
    }
    // Not a range for: its ++ throws on a read error
    for (; !code && items != fs::directory_iterator(); items.increment(code))
    {
        const fs::directory_entry &item = *items;
        LocalEntry entry;
        entry.name = item.path().filename().native();
        std::error_code ignored;
        // A link to a folder is a folder; a broken link is a file
        entry.directory = item.is_directory(ignored);
        entry.size = (entry.directory || !item.is_regular_file(ignored)) ? 0 : item.file_size(ignored);
        entry.modified = modified_time(item.path());
        entries->push_back(entry);
    }
#endif
    std::sort(entries->begin(), entries->end(), listed_before);
    return true;
}

std::vector<LocalDrive> list_local_drives()
{
    std::vector<LocalDrive> drives;
#ifdef _WIN32
    wchar_t roots[512];
    const DWORD length = GetLogicalDriveStringsW((DWORD)(sizeof(roots) / sizeof(roots[0])), roots);
    if (length == 0 || length > sizeof(roots) / sizeof(roots[0]))
    {
        return drives;
    }
    // An empty card reader or DVD drive must not pop up "insert a disk"
    const UINT old_mode = SetErrorMode(SEM_FAILCRITICALERRORS);
    for (const wchar_t *root = roots; *root != L'\0'; root += wcslen(root) + 1)
    {
        LocalDrive drive;
        drive.root = root;
        drive.type = drive_type(GetDriveTypeW(root));
        wchar_t label[MAX_PATH + 1] = L"";
        drive.ready = GetVolumeInformationW(root, label, MAX_PATH + 1, NULL, NULL, NULL, NULL, 0) != FALSE;
        drive.label = utf8(label);
        ULARGE_INTEGER free_bytes = {}, total_bytes = {};
        if (!drive.ready || !GetDiskFreeSpaceExW(root, &free_bytes, &total_bytes, NULL))
        {
            free_bytes.QuadPart = total_bytes.QuadPart = 0;
        }
        drive.free_bytes = free_bytes.QuadPart;
        drive.total_bytes = total_bytes.QuadPart;
        drives.push_back(drive);
    }
    SetErrorMode(old_mode);
#else
    const char *home = getenv("HOME");
    if (home != nullptr && home[0] == '/')
    {
        drives.push_back(local_drive(home, "Home", LOCAL_DRIVE_HOME));
    }
    drives.push_back(local_drive("/", "File system", LOCAL_DRIVE_FIXED));
    std::set<std::string> seen;
    std::ifstream mounts("/proc/self/mounts");
    std::string line;
    while (std::getline(mounts, line))
    {
        char source[4096], target[4096], type[256];
        if (sscanf(line.c_str(), "%4095s %4095s %255s", source, target, type) != 3)
        {
            continue;
        }
        const std::string place = unescaped(target);
        if (is_user_mount(place) && seen.insert(place).second)
        {
            drives.push_back(local_drive(place, fs::path(place).filename().string(), mount_type(source, type)));
        }
    }
#endif
    return drives;
}

std::string local_time_text(uint64_t file_time)
{
    LocalTime parts;
    if (!to_local_time(file_time, &parts))
    {
        return std::string();
    }
    return format("%04u-%02u-%02u %02u:%02u", parts.year, parts.month, parts.day, parts.hour, parts.minute);
}

std::string local_drive_text(const LocalDrive &drive)
{
#ifdef _WIN32
    const std::string name = utf8(drive.root.substr(0, 2)) + (drive.label.empty() ? "" : "  " + drive.label);
#else
    const std::string name = (drive.label.empty() ? drive.root : drive.label + "  " + drive.root);
#endif
    if (!drive.ready)
    {
        return name + format("  (%s, no disk)", drive_type_name(drive.type));
    }
    return name + format("  (%s, %s free of %s)", drive_type_name(drive.type), size_text(drive.free_bytes).c_str(), size_text(drive.total_bytes).c_str());
}

} // namespace fatxgui
