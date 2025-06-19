// See drive_survey.hpp

#include "drive_survey.hpp"

#include <string.h>
#include <vector>

#include "fatx_resize.hpp" // FATX_RESIZING_SIGNATURE
#include "fatx_trim.hpp"   // PhysicalDisk
#include "platform.hpp"    // SYSTEM_NAME
#include "xbox_hdd_format.hpp"
#include "text.hpp"

namespace fatxgui
{

bool is_blank(const unsigned char *data, size_t length)
{
    for (size_t i = 0; i < length; i++)
    {
        if (data[i] != 0x00 && data[i] != 0xFF)
        {
            return false;
        }
    }
    return true;
}

namespace
{

const size_t MBR_SIGNATURE_OFFSET = 510;

// What sector 0 holds
void read_content(PhysicalDisk &disk, DriveInfo *info)
{
    unsigned char sector[HDD_SECTOR_SIZE];
    if (!disk.Read(0, sector, sizeof(sector)))
    {
        return;
    }
    XboxPartitionTable table;
    memcpy(&table, sector, sizeof(table));
    uint32_t signature;
    memcpy(&signature, sector, 4);
    if (PartitionTableEditor::HasMagic(table))
    {
        info->content = DRIVE_XBOX_TABLE;
        const PartitionTableEditor editor(table, info->bytes / HDD_SECTOR_SIZE, table.Version != XBOX_TABLE_VERSION_LBA48_V3, false);
        info->partitions = editor.GetActivePartitionCount();
    }
    else if (signature == FATX_signature || signature == FATX_RESIZING_SIGNATURE)
    {
        info->content = DRIVE_FATX;
    }
    info->windows_partition_table = sector[MBR_SIGNATURE_OFFSET] == 0x55 && sector[MBR_SIGNATURE_OFFSET + 1] == 0xAA;
}

// Anything but 0x00 and 0xFF in the first 4 MB (or what can't be read)
bool has_data_at_start(PhysicalDisk &disk, uint64_t bytes)
{
    const uint64_t length = bytes < DRIVE_START_BYTES ? bytes : DRIVE_START_BYTES;
    std::vector<unsigned char> chunk(1024 * 1024);
    for (uint64_t offset = 0; offset < length; offset += chunk.size())
    {
        const uint32_t part = (uint32_t)((length - offset < chunk.size()) ? length - offset : chunk.size());
        if (!disk.Read(offset, chunk.data(), part) || !is_blank(chunk.data(), part))
        {
            return true;
        }
    }
    return false;
}

} // namespace

bool survey_drive(int number, DriveInfo *info)
{
    PhysicalDisk disk;
    unsigned long error = 0;
    if (!disk.Open(drive_path(number).c_str(), false, &error))
    {
        return false;
    }
    *info = DriveInfo();
    info->number = number;
    info->bytes = disk.Size();
    describe_drive(number, info);
    read_content(disk, info);
    info->data_at_start = has_data_at_start(disk, info->bytes);
    info->mounted_volumes = mounted_volumes_on(number);
    return true;
}

bool is_same_drive(const DriveInfo &picked, const DriveInfo &now)
{
    const bool same_hardware = now.bytes == picked.bytes && now.model == picked.model && now.serial == picked.serial;
    const bool same_contents = now.content == picked.content && now.partitions == picked.partitions &&
                               now.windows_partition_table == picked.windows_partition_table && now.data_at_start == picked.data_at_start;
    return same_hardware && same_contents;
}

std::string format_refusal(const DriveInfo &drive)
{
    if (!drive.mounted_volumes.empty())
    {
        return std::string(SYSTEM_NAME) + " has volumes on it mounted (" + drive.mounted_volumes + "): unmount or remove them first.";
    }
    if (!drive.usb || !drive.removable)
    {
        return "Only removable USB drives (sticks and card readers) are formatted.";
    }
    if (drive.bytes > FORMAT_MAX_BYTES)
    {
        return "Only drives up to 4 GB are formatted.";
    }
    if (drive.bytes < FATX_HEADER_BYTES * 16)
    {
        return "It's too small for FATX.";
    }
    return std::string();
}

bool can_format(const DriveInfo &drive)
{
    return format_refusal(drive).empty();
}

std::string xbox_format_refusal(const DriveInfo &drive)
{
    if (!drive.mounted_volumes.empty())
    {
        return std::string(SYSTEM_NAME) + " has volumes on it mounted (" + drive.mounted_volumes + "): unmount or remove them first.";
    }
    if (drive.bytes < XBOX_HDD_MIN_BYTES)
    {
        return "It's smaller than the stock Xbox layout (" + size_text(XBOX_HDD_MIN_BYTES) + ").";
    }
    return std::string();
}

std::string drive_label(const DriveInfo &drive)
{
    return drive_name(drive.number) + " (" + (drive.model.empty() ? "" : drive.model + ", ") + size_text(drive.bytes) + ")";
}

std::vector<std::string> drive_loss_lines(const DriveInfo &drive)
{
    std::vector<std::string> lines = {"Everything on " + drive_label(drive) + " is erased."};
    if (drive.content == DRIVE_XBOX_TABLE)
    {
        lines.push_back(format("It holds an Xbox partition table with %d partitions: all of them are lost.", drive.partitions));
    }
    else if (drive.content == DRIVE_FATX)
    {
        lines.push_back("It holds a FATX volume: its files are lost.");
    }
    if (drive.windows_partition_table)
    {
        lines.push_back("Its PC partition table (MBR or GPT) goes too, with any partitions it lists.");
    }
    return lines;
}

} // namespace fatxgui
