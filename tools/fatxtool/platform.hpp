#ifndef FATXTOOL_PLATFORM_H_
#define FATXTOOL_PLATFORM_H_

// What differs between Windows and Linux for fatxtool and fatxgui: files
// named by std::filesystem paths, 64 bit file offsets, flushing to the disk,
// and how drives are named. platform_windows.cpp and platform_linux.cpp.

#include "partition.hpp"

#include <filesystem>
#include <stdio.h>
#include <string>

// fopen for any path (wide on Windows); NULL if it can't be opened
FILE *open_file(const std::filesystem::path &path, const char *mode);

bool seek_file(FILE *file, uint64_t offset);
uint64_t file_size(FILE *file);
// Flushes the C buffer, then the system's cache to the disk
bool sync_file(FILE *file);
// Makes the file longer (unwritten parts read as zeros) or shorter
bool set_file_size(FILE *file, uint64_t bytes);
// Unwritten parts then take no space (NTFS; files on Linux always are)
void make_sparse(FILE *file);

bool is_terminal(FILE *file);

// Like strcmp and strncmp, for ASCII letters in either case
int compare_ignoring_case(const char *a, const char *b);
int compare_ignoring_case(const char *a, const char *b, size_t count);

// UTF-8, for messages; names that don't convert still show something
std::string path_text(const std::filesystem::path &path);

// ---- Times, counted like Windows' FILETIME: 100 ns steps since 1601, UTC.
// 0 means unknown.

uint64_t modified_time(const std::filesystem::path &path);
uint64_t current_time();

struct LocalTime
{
    unsigned int year, month, day, hour, minute, second;
};

// In the PC's time zone; false for 0 or a time that can't be converted
bool to_local_time(uint64_t file_time, LocalTime *local);

// ---- Drives

// \\.\PhysicalDriveN on Windows, /dev/... or any block device on Linux
bool is_drive_path(const std::filesystem::path &path);

// What the error code PhysicalDisk::Open gave means
bool is_access_denied(unsigned long error);
bool is_not_found(unsigned long error);
// Linux: something holds the drive, such as one of its volumes being mounted
bool is_busy(unsigned long error);

// "Windows" or "Linux", for messages
extern const char *const SYSTEM_NAME;
// "run as administrator" or "run as root"
extern const char *const NEEDS_ADMIN;
// "\\\\.\\PhysicalDriveN" or "/dev/sdX"
extern const char *const DRIVE_EXAMPLE;
// What lets the system write to a whole drive: "remove the drive's
// partitions in Disk Management", "unmount its volumes"
extern const char *const RELEASE_DRIVE_HINT;
// Where deleted files go: "the Recycle Bin", "the trash"
extern const char *const TRASH_NAME;
// Where the user finds a drive's name
extern const char *const DRIVE_NAMES_HINT;

#endif // FATXTOOL_PLATFORM_H_
