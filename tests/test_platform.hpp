#ifndef TEST_PLATFORM_HPP_
#define TEST_PLATFORM_HPP_

// Temporary files for the tests, on Windows and Linux

#include <filesystem>
#include <string>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

inline int test_process_id()
{
#ifdef _WIN32
    return _getpid();
#else
    return (int)getpid();
#endif
}

// name, made unique to this run, in the temporary folder
inline std::filesystem::path test_temp_path(const std::string &name)
{
    return std::filesystem::temp_directory_path() / (name + "_" + std::to_string(test_process_id()));
}

// Where a file that stands in for a drive goes: the temporary folder on
// Windows, /dev/shm on Linux (a folder of files under /dev, where drives are)
inline std::filesystem::path test_drive_file(const std::string &name)
{
#ifdef _WIN32
    return test_temp_path(name);
#else
    return "/dev/shm/" + name + "_" + std::to_string(test_process_id());
#endif
}

// The path PhysicalDisk and DiskTarget take for a drive, for such a file
inline std::string as_drive_path(const std::filesystem::path &file)
{
#ifdef _WIN32
    return "\\\\.\\" + file.string();
#else
    return file.string();
#endif
}

#endif // TEST_PLATFORM_HPP_
