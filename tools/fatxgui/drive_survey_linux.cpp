// The Linux half of drive_survey.hpp: the whole disks in /sys/block, what
// they say about themselves, and what uses them (mounts, swap, device mapper)

#include "drive_survey.hpp"

#include <ctype.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>
#include <sstream>

namespace fatxgui
{

namespace fs = std::filesystem;

namespace
{

const char SYS_BLOCK[] = "/sys/block";

// Kernel names, numbered in the order they were first seen, so a number
// stays the same drive name for as long as the program runs
std::mutex g_names_mutex;
std::vector<std::string> g_names;

int number_for(const std::string &name)
{
    std::lock_guard<std::mutex> lock(g_names_mutex);
    const auto found = std::find(g_names.begin(), g_names.end(), name);
    if (found != g_names.end())
    {
        return (int)(found - g_names.begin());
    }
    g_names.push_back(name);
    return (int)g_names.size() - 1;
}

std::string name_for(int number)
{
    std::lock_guard<std::mutex> lock(g_names_mutex);
    return (number >= 0 && number < (int)g_names.size()) ? g_names[number] : std::string();
}

// Block devices that are never an Xbox drive
bool is_virtual(const std::string &name)
{
    static const char *const prefixes[] = {"loop", "ram", "zram", "sr", "dm-", "md", "fd", "nbd"};
    for (const char *prefix : prefixes)
    {
        if (name.rfind(prefix, 0) == 0)
        {
            return true;
        }
    }
    return false;
}

std::string trimmed(std::string text)
{
    while (!text.empty() && (text.back() == ' ' || text.back() == '\n' || text.back() == '\t'))
    {
        text.pop_back();
    }
    const size_t first = text.find_first_not_of(" \t");
    return first == std::string::npos ? std::string() : text.substr(first);
}

// The first line of a sysfs file, trimmed; "" if there is none
std::string read_line(const fs::path &path)
{
    std::ifstream file(path);
    std::string line;
    std::getline(file, line);
    return trimmed(line);
}

// The disk and its partitions ("sdb", "sdb1", ...)
std::vector<std::string> disk_and_partitions(const std::string &disk)
{
    std::vector<std::string> names = {disk};
    std::error_code error;
    for (const fs::directory_entry &item : fs::directory_iterator(fs::path(SYS_BLOCK) / disk, error))
    {
        const std::string name = item.path().filename().string();
        if (name.rfind(disk, 0) == 0 && fs::exists(item.path() / "partition", error))
        {
            names.push_back(name);
        }
    }
    return names;
}

// What's built on a device: device mapper (LVM, LUKS) and RAID devices,
// and what's built on those
void add_holders(const std::string &name, std::set<std::string> *names)
{
    std::error_code error;
    const fs::path holders = fs::path("/sys/class/block") / name / "holders";
    for (const fs::directory_entry &item : fs::directory_iterator(holders, error))
    {
        const std::string holder = item.path().filename().string();
        if (names->insert(holder).second)
        {
            add_holders(holder, names);
        }
    }
}

// "/dev/sdb1" for a mount's source, following links (/dev/mapper/x is
// /dev/dm-0); "" if it isn't a device
std::string device_name(const std::string &source)
{
    if (source.rfind("/dev/", 0) != 0)
    {
        return std::string();
    }
    std::error_code error;
    const fs::path real = fs::canonical(source, error);
    return error ? std::string() : real.filename().string();
}

// The octal escapes /proc/self/mountinfo uses for spaces and the like
std::string unescaped(const std::string &text)
{
    std::string out;
    for (size_t i = 0; i < text.size(); i++)
    {
        if (text[i] == '\\' && i + 3 < text.size() && isdigit((unsigned char)text[i + 1]))
        {
            out += (char)strtol(text.substr(i + 1, 3).c_str(), nullptr, 8);
            i += 3;
            continue;
        }
        out += text[i];
    }
    return out;
}

struct Mount
{
    std::string device_number; // "8:1"; btrfs has one of its own, no device's
    std::string source;        // "/dev/sdb1", but "/dev/root" on some systems, which may not exist
    std::string place;         // "/mnt (ext4)"
};

// A line of /proc/self/mountinfo:
// 36 35 8:17 / /mnt rw,noatime shared:1 - ext4 /dev/sdb1 rw
// with any number of fields before the "-"
Mount parse_mount(const std::string &line)
{
    Mount mount;
    std::istringstream fields(line);
    std::string id, parent, root, target, type;
    fields >> id >> parent >> mount.device_number >> root >> target;
    std::string field;
    while (fields >> field && field != "-")
    {
    }
    fields >> type >> mount.source;
    mount.place = unescaped(target) + " (" + type + ")";
    return mount;
}

// "sdb1" for "8:17"; "" if no device has that number
std::string numbered_device_name(const std::string &device_number)
{
    std::error_code error;
    const fs::path real = fs::canonical(fs::path("/sys/dev/block") / device_number, error);
    return error ? std::string() : real.filename().string();
}

// Where these devices are mounted, each place once
std::vector<std::string> mount_places(const std::set<std::string> &devices)
{
    std::vector<std::string> places;
    std::ifstream mounts("/proc/self/mountinfo");
    std::string line;
    while (std::getline(mounts, line))
    {
        const Mount mount = parse_mount(line);
        const bool on_devices = devices.count(device_name(mount.source)) != 0 || devices.count(numbered_device_name(mount.device_number)) != 0;
        if (on_devices && std::find(places.begin(), places.end(), mount.place) == places.end())
        {
            places.push_back(mount.place);
        }
    }
    return places;
}

} // namespace

std::vector<int> drive_numbers()
{
    std::vector<std::string> names;
    std::error_code error;
    for (const fs::directory_entry &item : fs::directory_iterator(SYS_BLOCK, error))
    {
        const std::string name = item.path().filename().string();
        if (!is_virtual(name) && read_line(item.path() / "size") != "0")
        {
            names.push_back(name);
        }
    }
    std::sort(names.begin(), names.end());
    std::vector<int> numbers;
    for (const std::string &name : names)
    {
        numbers.push_back(number_for(name));
    }
    return numbers;
}

std::string drive_path(int number)
{
    const std::string name = name_for(number);
    // A number never handed out: a path that can't be opened
    return name.empty() ? "/dev/fatxgui-no-such-drive-" + std::to_string(number) : "/dev/" + name;
}

std::string drive_name(int number)
{
    const std::string name = name_for(number);
    return name.empty() ? "drive " + std::to_string(number) : name;
}

void describe_drive(int number, DriveInfo *info)
{
    const std::string name = name_for(number);
    if (name.empty())
    {
        return;
    }
    const fs::path block = fs::path(SYS_BLOCK) / name;
    const std::string vendor = read_line(block / "device" / "vendor");
    const std::string model = read_line(block / "device" / "model");
    info->model = trimmed(vendor + (vendor.empty() ? "" : " ") + model);
    // SCSI and SATA disks have it on the device, NVMe ones on the block device
    const std::string wwid = read_line(block / "device" / "wwid");
    info->serial = wwid.empty() ? read_line(block / "wwid") : wwid;
    std::error_code error;
    // The device's place in the bus tree, e.g. .../usb2/2-1/2-1:1.0/host6/...
    const std::string place = fs::canonical(block, error).string();
    info->usb = !error && place.find("/usb") != std::string::npos;
    info->removable = read_line(block / "removable") == "1";
}

std::string mounted_volumes_on(int number)
{
    const std::string disk = name_for(number);
    if (disk.empty())
    {
        return std::string();
    }
    std::set<std::string> names;
    for (const std::string &name : disk_and_partitions(disk))
    {
        names.insert(name);
        add_holders(name, &names);
    }

    std::vector<std::string> places = mount_places(names);
    std::string line;
    std::ifstream swaps("/proc/swaps");
    std::getline(swaps, line); // The column names
    while (std::getline(swaps, line))
    {
        char source[4096];
        if (sscanf(line.c_str(), "%4095s", source) == 1 && names.count(device_name(source)) != 0)
        {
            places.push_back("swap");
        }
    }
    // In use but not mounted, e.g. a locked LUKS volume or an LVM volume group
    if (places.empty())
    {
        for (const std::string &name : names)
        {
            if (name.rfind("dm-", 0) == 0 || name.rfind("md", 0) == 0)
            {
                places.push_back("in use by " + name);
            }
        }
    }

    std::string mounted;
    for (const std::string &place : places)
    {
        mounted += (mounted.empty() ? "" : ", ") + place;
    }
    return mounted;
}

void refresh_drive_layout(int number)
{
    const int fd = open(drive_path(number).c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0)
    {
        return;
    }
    ioctl(fd, BLKRRPART);
    close(fd);
}

} // namespace fatxgui
