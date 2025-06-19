// See platform.hpp

// Lean, because the full windows.h pulls in <winioctl.h>, which would pick
// up the Xbox version in src/
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "platform.hpp"

#include <algorithm>
#include <io.h>
#include <string.h>

namespace fs = std::filesystem;

const char *const SYSTEM_NAME = "Windows";
const char *const NEEDS_ADMIN = "run as administrator";
const char *const DRIVE_EXAMPLE = "\\\\.\\PhysicalDriveN";
const char *const RELEASE_DRIVE_HINT = "remove the drive's partitions in Disk Management";
const char *const TRASH_NAME = "the Recycle Bin";
const char *const DRIVE_NAMES_HINT = "Disk Management shows the disk numbers";

FILE *open_file(const fs::path &path, const char *mode)
{
    wchar_t wide_mode[8] = L"";
    for (size_t i = 0; mode[i] != '\0' && i + 1 < sizeof(wide_mode) / sizeof(wide_mode[0]); i++)
    {
        wide_mode[i] = (wchar_t)mode[i];
        wide_mode[i + 1] = L'\0';
    }
    FILE *file = NULL;
    return (_wfopen_s(&file, path.c_str(), wide_mode) == 0) ? file : NULL;
}

bool seek_file(FILE *file, uint64_t offset)
{
    return _fseeki64(file, (__int64)offset, SEEK_SET) == 0;
}

uint64_t file_size(FILE *file)
{
    _fseeki64(file, 0, SEEK_END);
    return (uint64_t)_ftelli64(file);
}

bool sync_file(FILE *file)
{
    return fflush(file) == 0 && _commit(_fileno(file)) == 0;
}

bool set_file_size(FILE *file, uint64_t bytes)
{
    return fflush(file) == 0 && _chsize_s(_fileno(file), (__int64)bytes) == 0;
}

void make_sparse(FILE *file)
{
#ifndef FSCTL_SET_SPARSE
#define FSCTL_SET_SPARSE 0x000900C4
#endif
    DWORD returned = 0;
    DeviceIoControl((HANDLE)_get_osfhandle(_fileno(file)), FSCTL_SET_SPARSE, NULL, 0, NULL, 0, &returned, NULL);
}

bool is_terminal(FILE *file)
{
    return _isatty(_fileno(file)) != 0;
}

int compare_ignoring_case(const char *a, const char *b)
{
    return _stricmp(a, b);
}

int compare_ignoring_case(const char *a, const char *b, size_t count)
{
    return _strnicmp(a, b, count);
}

std::string path_text(const fs::path &path)
{
    // Not u8string(): it throws on names that aren't valid UTF-16, which NTFS allows
    const std::wstring &wide = path.native();
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), NULL, 0, NULL, NULL);
    std::string text(length, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), text.data(), length, NULL, NULL);
    return text;
}

bool is_drive_path(const fs::path &path)
{
    const std::wstring any_device = L"\\\\.\\";
    const std::wstring long_path = L"\\\\?\\";
    std::wstring name = path.native();
    std::replace(name.begin(), name.end(), L'/', L'\\');
    if (name.rfind(any_device, 0) == 0)
    {
        return true;
    }
    if (name.rfind(long_path, 0) != 0)
    {
        return false;
    }
    // \\?\C:\x, \\?\UNC\x and \\?\Volume{...}\x are files; the rest are devices
    const std::wstring device = name.substr(long_path.size());
    const size_t name_end = device.find(L'\\');
    const bool has_file = name_end != std::wstring::npos && name_end + 1 < device.size();
    const bool on_volume = (name_end == 2 && device[1] == L':') || _wcsnicmp(device.c_str(), L"UNC\\", 4) == 0 || _wcsnicmp(device.c_str(), L"Volume{", 7) == 0;
    return !(on_volume && has_file);
}

bool is_access_denied(unsigned long error)
{
    return error == ERROR_ACCESS_DENIED;
}

bool is_not_found(unsigned long error)
{
    return error == ERROR_FILE_NOT_FOUND;
}

bool is_busy(unsigned long)
{
    return false; // Windows opens it, then refuses writes: DiskTarget::Open tries one
}

uint64_t modified_time(const fs::path &path)
{
    std::error_code error;
    const fs::file_time_type time = fs::last_write_time(path, error);
    // MSVC's file clock counts 100 ns steps from 1601, like FILETIME
    return error ? 0 : (uint64_t)time.time_since_epoch().count();
}

uint64_t current_time()
{
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    return (uint64_t)now.dwHighDateTime << 32 | now.dwLowDateTime;
}

bool to_local_time(uint64_t file_time, LocalTime *local)
{
    FILETIME utc, here;
    utc.dwLowDateTime = (DWORD)file_time;
    utc.dwHighDateTime = (DWORD)(file_time >> 32);
    SYSTEMTIME parts;
    if (file_time == 0 || !FileTimeToLocalFileTime(&utc, &here) || !FileTimeToSystemTime(&here, &parts))
    {
        return false;
    }
    *local = {parts.wYear, parts.wMonth, parts.wDay, parts.wHour, parts.wMinute, parts.wSecond};
    return true;
}
