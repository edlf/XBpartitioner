#ifndef FATXGUI_DRIVE_SURVEY_HPP_
#define FATXGUI_DRIVE_SURVEY_HPP_

// What's on each of the PC's physical drives, read only: an Xbox partition
// table, a FATX volume straight on the drive (like a memory unit), or
// something else, and which volumes the system has mounted on it.
// drive_survey_windows.cpp and drive_survey_linux.cpp say what differs.

#include <stdint.h>
#include <string>
#include <vector>

namespace fatxgui
{

enum DriveContent
{
    DRIVE_XBOX_TABLE, // Xbox partition table in sector 0
    DRIVE_FATX,       // FATX from sector 0, no table
    DRIVE_OTHER
};

struct DriveInfo
{
    int number = -1; // See drive_numbers()
    uint64_t bytes = 0;
    std::string model;
    std::string serial;     // Empty if it gives none
    bool usb = false;       // Connected by USB
    bool removable = false; // Says its media is removable, as USB sticks and card readers do
    DriveContent content = DRIVE_OTHER;
    int partitions = 0;                   // With an Xbox table: the ones in use
    bool windows_partition_table = false; // MBR or GPT, as PCs use
    bool data_at_start = false;           // Bytes other than 0x00 and 0xFF in its first 4 MB
    // Volumes the system has mounted on it, or that are in use otherwise:
    // "C:, D:\Mount, a volume without a drive letter (NTFS)" on Windows,
    // "/boot/efi, / (ext4), swap" on Linux; empty if none
    std::string mounted_volumes;
};

// The drives to look at. Windows: PhysicalDrive0 to 31. Linux: the whole
// disks in /sys/block (not loop, RAM, optical or device mapper devices),
// numbered by name for as long as the program runs.
std::vector<int> drive_numbers();
// "\\.\PhysicalDrive3" or "/dev/sdb"
std::string drive_path(int number);
// "PhysicalDrive3" or "sdb"
std::string drive_name(int number);

// False if there is no such drive or it can't be read (no administrator or
// root rights)
bool survey_drive(int number, DriveInfo *info);

// Whether a drive looked at again is still the one that was picked, holding
// what it held: two drives of a model differ in their serial or contents
bool is_same_drive(const DriveInfo &picked, const DriveInfo &now);

// What the drive says about itself: "Kingston DataTraveler 3.0", its bus and
// whether its media is removable
void describe_drive(int number, DriveInfo *info);

// The volumes the system has mounted on the drive, as DriveInfo lists them;
// needs no administrator or root rights
std::string mounted_volumes_on(int number);

// How much of a drive's start is looked at for data an Xbox format may lose
const uint64_t DRIVE_START_BYTES = 4ULL * 1024 * 1024;

// Clean: nothing but 0x00 and 0xFF bytes
bool is_blank(const unsigned char *data, size_t length);

// The biggest drive that may be formatted as FATX
const uint64_t FORMAT_MAX_BYTES = 4ULL * 1024 * 1024 * 1024;

// Why it may not be formatted as FATX, or empty if it may: only removable USB
// drives up to 4 GB (sticks and cards, like a memory unit), never one with a
// mounted volume
std::string format_refusal(const DriveInfo &drive);
bool can_format(const DriveInfo &drive);

// Why it may not be formatted as an Xbox hard drive, or empty if it may:
// never one with a mounted volume, and big enough for the stock layout
std::string xbox_format_refusal(const DriveInfo &drive);

// "PhysicalDrive3 (Kingston DataTraveler, 14.92 GB)", "sdb (...)" on Linux
std::string drive_label(const DriveInfo &drive);
// What formatting it erases, a line each, for the confirmation
std::vector<std::string> drive_loss_lines(const DriveInfo &drive);

// Asks the system to read the drive's layout again, after it was formatted
void refresh_drive_layout(int number);

} // namespace fatxgui

#endif // FATXGUI_DRIVE_SURVEY_HPP_
