// See platform.hpp

#include "platform.hpp"

#include <chrono>
#include <errno.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

namespace fs = std::filesystem;

static_assert(sizeof(off_t) == 8, "Drives need 64 bit offsets: build with _FILE_OFFSET_BITS=64");

const char *const SYSTEM_NAME = "Linux";
const char *const NEEDS_ADMIN = "run as root (sudo)";
const char *const DRIVE_EXAMPLE = "/dev/sdX";
const char *const RELEASE_DRIVE_HINT = "unmount its volumes (and close whatever else has it open)";
const char *const TRASH_NAME = "the trash";
const char *const DRIVE_NAMES_HINT = "lsblk shows the drives";

FILE *open_file(const fs::path &path, const char *mode)
{
    return fopen(path.c_str(), mode);
}

bool seek_file(FILE *file, uint64_t offset)
{
    return fseeko(file, (off_t)offset, SEEK_SET) == 0;
}

uint64_t file_size(FILE *file)
{
    fseeko(file, 0, SEEK_END);
    return (uint64_t)ftello(file);
}

bool sync_file(FILE *file)
{
    return fflush(file) == 0 && fsync(fileno(file)) == 0;
}

bool set_file_size(FILE *file, uint64_t bytes)
{
    return fflush(file) == 0 && ftruncate(fileno(file), (off_t)bytes) == 0;
}

void make_sparse(FILE *)
{
    // Files are sparse already where the file system allows it
}

bool is_terminal(FILE *file)
{
    return isatty(fileno(file)) != 0;
}

int compare_ignoring_case(const char *a, const char *b)
{
    return strcasecmp(a, b);
}

int compare_ignoring_case(const char *a, const char *b, size_t count)
{
    return strncasecmp(a, b, count);
}

std::string path_text(const fs::path &path)
{
    return path.string(); // Already UTF-8 (or whatever bytes the name has)
}

bool is_drive_path(const fs::path &path)
{
    // Also a relative path or a link to one
    struct stat info;
    return path.native().rfind("/dev/", 0) == 0 || (stat(path.c_str(), &info) == 0 && S_ISBLK(info.st_mode));
}

bool is_access_denied(unsigned long error)
{
    return error == EACCES || error == EPERM;
}

bool is_not_found(unsigned long error)
{
    return error == ENOENT || error == ENXIO || error == ENODEV;
}

bool is_busy(unsigned long error)
{
    return error == EBUSY;
}

namespace
{

// 1601 to 1970, in 100 ns steps
const uint64_t UNIX_EPOCH_FILE_TIME = 116444736000000000ULL;
const uint64_t STEPS_PER_SECOND = 10000000;

uint64_t file_time_of(std::chrono::system_clock::time_point time)
{
    const auto steps = std::chrono::duration_cast<std::chrono::duration<int64_t, std::ratio<1, 10000000>>>(time.time_since_epoch()).count();
    return (steps < -(int64_t)UNIX_EPOCH_FILE_TIME) ? 0 : (uint64_t)(steps + (int64_t)UNIX_EPOCH_FILE_TIME);
}

} // namespace

uint64_t modified_time(const fs::path &path)
{
    std::error_code error;
    const fs::file_time_type time = fs::last_write_time(path, error);
    if (error)
    {
        return 0;
    }
    // C++17 has no clock_cast: move it over by the clocks' difference now
    const auto system = std::chrono::time_point_cast<std::chrono::system_clock::duration>(time - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
    return file_time_of(system);
}

uint64_t current_time()
{
    return file_time_of(std::chrono::system_clock::now());
}

bool to_local_time(uint64_t file_time, LocalTime *local)
{
    if (file_time < UNIX_EPOCH_FILE_TIME)
    {
        return false;
    }
    const time_t seconds = (time_t)((file_time - UNIX_EPOCH_FILE_TIME) / STEPS_PER_SECOND);
    struct tm parts;
    if (localtime_r(&seconds, &parts) == NULL)
    {
        return false;
    }
    *local = {(unsigned int)parts.tm_year + 1900, (unsigned int)parts.tm_mon + 1, (unsigned int)parts.tm_mday, (unsigned int)parts.tm_hour, (unsigned int)parts.tm_min, (unsigned int)parts.tm_sec};
    return true;
}
