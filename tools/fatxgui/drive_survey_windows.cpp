// The Windows half of drive_survey.hpp: what a drive says about itself and
// which volumes are mounted on it

// Lean, because the full windows.h pulls in <winioctl.h>, which would pick
// up the Xbox version in src\. The definitions needed are below.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "drive_survey.hpp"

#include <string.h>
#include <vector>

#include "text.hpp"

namespace fatxgui
{

namespace
{

const DWORD IOCTL_STORAGE_QUERY_PROPERTY_ = 0x002D1400;
const DWORD IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS_ = 0x00560000;
const DWORD IOCTL_DISK_UPDATE_PROPERTIES_ = 0x00070140;

// STORAGE_DEVICE_DESCRIPTOR: where the fields used here are
const size_t DESCRIPTOR_REMOVABLE_OFFSET = 10;
const size_t DESCRIPTOR_VENDOR_OFFSET = 12;
const size_t DESCRIPTOR_PRODUCT_OFFSET = 16;
const size_t DESCRIPTOR_SERIAL_OFFSET = 24;
const size_t DESCRIPTOR_BUS_OFFSET = 28;
const DWORD BUS_TYPE_USB = 7; // BusTypeUsb
// VOLUME_DISK_EXTENTS: the count, then 24 byte DISK_EXTENTs from offset 8,
// each starting with its disk number
const size_t EXTENTS_FIRST = 8;
const size_t EXTENT_BYTES = 24;
// Then no drive may be formatted
const char VOLUMES_UNKNOWN[] = "Windows doesn't say which";

// For queries only: no read or write access needed
HANDLE open_for_queries(const std::string &path)
{
    return CreateFileA(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
}

std::string trimmed(std::string text)
{
    while (!text.empty() && text.back() == ' ')
    {
        text.pop_back();
    }
    const size_t first = text.find_first_not_of(' ');
    return first == std::string::npos ? std::string() : text.substr(first);
}

std::string text_at(const std::vector<unsigned char> &buffer, DWORD offset)
{
    if (offset == 0 || offset >= buffer.size())
    {
        return std::string();
    }
    const char *text = (const char *)buffer.data() + offset;
    return trimmed(std::string(text, strnlen(text, buffer.size() - offset)));
}

} // namespace

void describe_drive(int number, DriveInfo *info)
{
    HANDLE handle = open_for_queries(drive_path(number));
    if (handle == INVALID_HANDLE_VALUE)
    {
        return;
    }
    DWORD query[3] = {0, 0, 0}; // StorageDeviceProperty, PropertyStandardQuery
    std::vector<unsigned char> descriptor(1024, 0);
    DWORD returned = 0;
    const BOOL ok = DeviceIoControl(handle, IOCTL_STORAGE_QUERY_PROPERTY_, query, sizeof(query), descriptor.data(), (DWORD)descriptor.size(), &returned, NULL);
    CloseHandle(handle);
    if (!ok || returned < DESCRIPTOR_BUS_OFFSET + 4)
    {
        return;
    }
    DWORD vendor_offset, product_offset, serial_offset, bus;
    memcpy(&vendor_offset, descriptor.data() + DESCRIPTOR_VENDOR_OFFSET, 4);
    memcpy(&product_offset, descriptor.data() + DESCRIPTOR_PRODUCT_OFFSET, 4);
    memcpy(&serial_offset, descriptor.data() + DESCRIPTOR_SERIAL_OFFSET, 4);
    memcpy(&bus, descriptor.data() + DESCRIPTOR_BUS_OFFSET, 4);
    const std::string vendor = text_at(descriptor, vendor_offset);
    const std::string product = text_at(descriptor, product_offset);
    info->model = trimmed(vendor + (vendor.empty() ? "" : " ") + product);
    info->serial = text_at(descriptor, serial_offset);
    info->usb = bus == BUS_TYPE_USB;
    info->removable = descriptor[DESCRIPTOR_REMOVABLE_OFFSET] != 0;
}

namespace
{

// What an optical, RAM or network volume, or a reader without a card, says
// when asked which disks it's on
bool means_no_disk(DWORD error)
{
    return error == ERROR_INVALID_FUNCTION || error == ERROR_NOT_SUPPORTED || error == ERROR_NOT_READY || error == ERROR_NO_MEDIA_IN_DRIVE;
}

// Whether a volume ("\\?\Volume{...}\") has any part on the disk, or may
// have: one that can't be asked counts, since formatting erases it
bool may_be_on_disk(const std::wstring &volume, int number)
{
    // Opened without the trailing backslash: the volume, not its root folder
    const std::wstring device = volume.substr(0, volume.size() - 1);
    HANDLE handle = CreateFileW(device.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return !means_no_disk(GetLastError());
    }
    std::vector<unsigned char> extents(EXTENTS_FIRST + 32 * EXTENT_BYTES, 0);
    DWORD returned = 0;
    const BOOL ok = DeviceIoControl(handle, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS_, NULL, 0, extents.data(), (DWORD)extents.size(), &returned, NULL);
    const DWORD error = GetLastError();
    CloseHandle(handle);
    if (!ok)
    {
        return !means_no_disk(error);
    }
    DWORD count;
    memcpy(&count, extents.data(), 4);
    for (DWORD i = 0; i < count && EXTENTS_FIRST + (i + 1) * EXTENT_BYTES <= extents.size(); i++)
    {
        DWORD disk;
        memcpy(&disk, extents.data() + EXTENTS_FIRST + i * EXTENT_BYTES, 4);
        if ((int)disk == number)
        {
            return true;
        }
    }
    return false;
}

// Where a volume is mounted ("C:", "D:\Mount"), or "a volume without a
// drive letter (NTFS)"; empty if Windows hasn't mounted a file system on it
std::string mounted_as(const std::wstring &volume)
{
    std::vector<wchar_t> paths(4096, L'\0');
    DWORD length = 0;
    std::string places;
    if (GetVolumePathNamesForVolumeNameW(volume.c_str(), paths.data(), (DWORD)paths.size(), &length))
    {
        for (const wchar_t *path = paths.data(); *path != L'\0'; path += wcslen(path) + 1)
        {
            std::wstring place = path;
            if (place.size() > 1 && place.back() == L'\\')
            {
                place.pop_back(); // "C:\" shows as "C:"
            }
            places += (places.empty() ? "" : ", ") + utf8(place);
        }
    }
    if (!places.empty())
    {
        return places;
    }
    wchar_t file_system[MAX_PATH + 1] = L"";
    if (GetVolumeInformationW(volume.c_str(), NULL, 0, NULL, NULL, NULL, file_system, MAX_PATH + 1))
    {
        return "a volume without a drive letter (" + utf8(file_system) + ")";
    }
    const DWORD error = GetLastError();
    const bool no_file_system = error == ERROR_UNRECOGNIZED_VOLUME || means_no_disk(error);
    return no_file_system ? std::string() : format("a volume that can't be read (error %lu)", error);
}

} // namespace

std::vector<int> drive_numbers()
{
    std::vector<int> numbers;
    for (int n = 0; n < 32; n++)
    {
        numbers.push_back(n);
    }
    return numbers;
}

std::string drive_path(int number)
{
    return format("\\\\.\\PhysicalDrive%d", number);
}

std::string drive_name(int number)
{
    return format("PhysicalDrive%d", number);
}

std::string mounted_volumes_on(int number)
{
    std::string mounted;
    wchar_t volume[MAX_PATH];
    HANDLE search = FindFirstVolumeW(volume, MAX_PATH);
    if (search == INVALID_HANDLE_VALUE)
    {
        return VOLUMES_UNKNOWN;
    }
    // An empty card reader must not pop up "insert a disk"
    const UINT old_mode = SetErrorMode(SEM_FAILCRITICALERRORS);
    do
    {
        if (may_be_on_disk(volume, number))
        {
            const std::string place = mounted_as(volume);
            mounted += place.empty() ? "" : (mounted.empty() ? "" : ", ") + place;
        }
    } while (FindNextVolumeW(search, volume, MAX_PATH));
    const bool saw_all = GetLastError() == ERROR_NO_MORE_FILES;
    FindVolumeClose(search);
    SetErrorMode(old_mode);
    return (mounted.empty() && !saw_all) ? VOLUMES_UNKNOWN : mounted;
}

void refresh_drive_layout(int number)
{
    HANDLE handle = CreateFileA(drive_path(number).c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return;
    }
    DWORD returned = 0;
    DeviceIoControl(handle, IOCTL_DISK_UPDATE_PROPERTIES_, NULL, 0, NULL, 0, &returned, NULL);
    CloseHandle(handle);
}

} // namespace fatxgui
