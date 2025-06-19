// See pc_image.hpp

#include "pc_image.hpp"
#include "fatx_edit.hpp"
#include "platform.hpp"

#include <string.h>

namespace fs = std::filesystem;

char partition_letter(int index)
{
    static const char standard[] = "ECXYZ";
    return (index < XBOX_STANDARD_PARTITION_COUNT) ? standard[index] : (char)('F' + index - XBOX_STANDARD_PARTITION_COUNT);
}

bool FileDevice::Read(uint64_t offset, void *buffer, uint32_t length)
{
    return seek_file(m_file, m_base + offset) && fread(buffer, 1, length, m_file) == length;
}

bool FileDevice::Write(uint64_t offset, const void *buffer, uint32_t length)
{
    return seek_file(m_file, m_base + offset) && fwrite(buffer, 1, length, m_file) == length;
}

bool FileDevice::Sync()
{
    return sync_file(m_file);
}

bool update_backup_tables(FatxDevice &disk, uint64_t disk_bytes, const XboxPartitionTable &old_table, const XboxPartitionTable &new_table)
{
    const uint64_t sectors = disk_bytes / HDD_SECTOR_SIZE;
    const uint64_t last_block = sectors & ~(uint64_t)(LBA_ALIGNMENT - 1);
    const uint64_t candidates[] = {(last_block > LBA_ALIGNMENT) ? last_block - LBA_ALIGNMENT : 0, (sectors > 1) ? sectors - 1 : 0};
    bool all_written = true;
    for (uint64_t lba : candidates)
    {
        XboxPartitionTable backup;
        // Sector 0 is the main table, not a backup (tiny images)
        if (lba == 0 || !disk.Read(lba * HDD_SECTOR_SIZE, &backup, sizeof(backup)))
        {
            continue;
        }
        XboxPartitionTable a = backup;
        XboxPartitionTable b = old_table;
        a.Version = b.Version = 0;
        if (memcmp(&a, &b, sizeof(a)) != 0)
        {
            continue;
        }
        XboxPartitionTable updated = new_table;
        updated.Version = backup.Version; // Keep a Titan backup's version
        all_written = disk.Write(lba * HDD_SECTOR_SIZE, &updated, sizeof(updated)) && all_written;
    }
    return all_written;
}

bool DiskTable::SetSize(uint64_t new_lba_size)
{
    XboxPartitionTable table;
    if (!m_disk.Read(0, &table, sizeof(table)) || !PartitionTableEditor::HasMagic(table))
    {
        return false;
    }
    const XboxPartitionTable old_table = table;
    XboxPartitionTableEntry &entry = table.TableEntries[m_index];
    entry.LBASize = (uint32_t)new_lba_size;
    if (table.Version != XBOX_TABLE_VERSION_LBA48_V3)
    {
        entry.LBASize_high = (uint16_t)(new_lba_size >> 32);
    }
    // The backups first, like XBpartitioner: a backup is only recognised by
    // matching sector 0, so once sector 0 changed a stale one is never found
    if (!update_backup_tables(m_disk, m_disk_bytes, old_table, table) || !m_disk.Sync())
    {
        return false;
    }
    return m_disk.Write(0, &table, sizeof(table)) && m_disk.Sync();
}

bool ImageTable::SetSize(uint64_t new_lba_size)
{
    if (m_index < 0)
    {
        return set_file_size(m_file, new_lba_size * HDD_SECTOR_SIZE);
    }

    FileDevice image(m_file, 0);
    DiskTable table(image, file_size(m_file), m_index);
    return table.SetSize(new_lba_size);
}

// ---- recluster

const char RECLUSTER_MAGIC[8] = {'X', 'B', 'P', 'R', 'C', 'L', '0', '1'};

static uint32_t fnv1a(const void *data, size_t length, uint32_t hash = 2166136261u)
{
    const unsigned char *bytes = (const unsigned char *)data;
    for (size_t i = 0; i < length; i++)
    {
        hash = (hash ^ bytes[i]) * 16777619u;
    }
    return hash;
}

fs::path recluster_plan_path(const fs::path &image)
{
    fs::path path = image;
    return path += ".recluster";
}

fs::path recluster_build_path(const fs::path &image)
{
    fs::path path = image;
    return path += ".recluster.tmp";
}

bool save_recluster_plan(const fs::path &path, const ReclusterPlanHeader &header, const std::vector<FatxRange> &ranges)
{
    fs::path part = path;
    part += ".part";
    FILE *file = open_file(part, "wb");
    if (file == NULL)
    {
        return false;
    }
    uint32_t checksum = fnv1a(&header, sizeof(header));
    bool ok = fwrite(&header, 1, sizeof(header), file) == sizeof(header);
    for (const FatxRange &range : ranges)
    {
        checksum = fnv1a(&range, sizeof(range), checksum);
        ok = ok && fwrite(&range, 1, sizeof(range), file) == sizeof(range);
    }
    ok = ok && fwrite(&checksum, 1, sizeof(checksum), file) == sizeof(checksum);
    ok = ok && sync_file(file);
    fclose(file);
    std::error_code error;
    if (ok)
    {
        fs::rename(part, path, error);
    }
    return ok && !error;
}

bool load_recluster_plan(const fs::path &path, ReclusterPlanHeader *header, std::vector<FatxRange> *ranges)
{
    FILE *file = open_file(path, "rb");
    if (file == NULL)
    {
        return false;
    }
    bool ok = fread(header, 1, sizeof(*header), file) == sizeof(*header) && memcmp(header->magic, RECLUSTER_MAGIC, sizeof(RECLUSTER_MAGIC)) == 0;
    uint32_t checksum = fnv1a(header, sizeof(*header));
    for (uint32_t i = 0; ok && i < header->range_count; i++)
    {
        FatxRange range;
        ok = fread(&range, 1, sizeof(range), file) == sizeof(range);
        checksum = fnv1a(&range, sizeof(range), checksum);
        ranges->push_back(range);
    }
    uint32_t stored = 0;
    ok = ok && fread(&stored, 1, sizeof(stored), file) == sizeof(stored) && stored == checksum;
    fclose(file);
    return ok;
}

bool is_recluster_unfinished(FatxReader &image, const ReclusterPlanHeader &plan)
{
    FatxOffsetReader partition(image, plan.partition_offset);
    unsigned char header[HDD_SECTOR_SIZE];
    uint32_t signature = 0;
    if (partition.Read(0, header, sizeof(header)))
    {
        memcpy(&signature, header + FATX_SIGNATURE_OFFSET, sizeof(signature));
    }
    uint64_t old_size;
    uint64_t new_size;
    // With a journal it's a resize that didn't finish
    return signature == FATX_RESIZING_SIGNATURE && !FatxFindInterruptedResize(partition, &old_size, &new_size);
}

bool remove_recluster_files(const fs::path &plan_path, const fs::path &build_path)
{
    std::error_code error;
    fs::remove(plan_path, error);
    if (error)
    {
        return false; // A plan without its build can't be finished
    }
    fs::remove(build_path, error);
    return !error;
}

// ---- make

std::string xbox_name(const fs::path &path)
{
    const std::string name = path_text(path.filename());
    return fatx_name_allowed(name) ? name : std::string();
}

std::vector<fs::path> folder_items(const fs::path &folder, std::error_code *error)
{
    std::vector<fs::path> items;
    // Not a range for: its ++ throws on a read error
    for (fs::directory_iterator item(folder, *error); !*error && item != fs::directory_iterator(); item.increment(*error))
    {
        items.push_back(item->path());
    }
    return items;
}

// ---- What a command works on

DiskTarget::~DiskTarget()
{
    m_image.reset();
    if (m_file != nullptr)
    {
        fclose(m_file);
    }
}

bool DiskTarget::IsDrivePath(const fs::path &path)
{
    return is_drive_path(path);
}

bool DiskTarget::IsImagePath(const fs::path &path)
{
    std::error_code error;
    const bool in_linux_memory = path_text(path.lexically_normal()).rfind("/dev/shm/", 0) == 0;
    return !IsDrivePath(path) || (in_linux_memory && !fs::is_block_file(path, error));
}

bool DiskTarget::Open(const fs::path &path, bool write, bool ata, std::string *error)
{
    if (IsDrivePath(path))
    {
        const std::string name = path_text(path);
        unsigned long code = 0;
        m_drive = std::make_unique<PhysicalDisk>();
        if (!m_drive->Open(name.c_str(), write || ata, &code))
        {
            m_drive.reset();
            if (is_access_denied(code))
            {
                *error = "Can't open " + name + ": " + NEEDS_ADMIN + ".";
            }
            else if (is_not_found(code))
            {
                *error = "There is no " + name + " (" + DRIVE_NAMES_HINT + ").";
            }
            else if (is_busy(code))
            {
                *error = "Can't write to " + name + ": it's in use. Is a volume on it mounted?";
            }
            else
            {
                *error = "Can't open " + name + " (error " + std::to_string(code) + ").";
            }
            return false;
        }
        m_size = m_drive->Size();
        // Windows refuses writes to disks with mounted volumes: find out now,
        // by writing sector 0 back as it is. Only on an Xbox drive, so a wrong
        // drive number never gets a write (its commands then refuse it, or the
        // first real write reports the problem).
        XboxPartitionTable sector;
        if (write && (!m_drive->Read(0, &sector, sizeof(sector)) ||
                      (PartitionTableEditor::HasMagic(sector) && !m_drive->Write(0, &sector, sizeof(sector)))))
        {
            *error = "The system doesn't allow writing to " + name + ". Is a volume on it mounted?";
            m_drive.reset();
            return false;
        }
        return true;
    }

    m_file = open_file(path, write ? "r+b" : "rb");
    if (m_file == nullptr)
    {
        *error = "Can't open " + path_text(path) + (write ? " for writing (read only, or open elsewhere?)." : ".");
        return false;
    }
    m_size = file_size(m_file);
    m_image = std::make_unique<FileDevice>(m_file, 0);
    return true;
}

bool DiskTarget::ReadTable(XboxPartitionTable *table)
{
    memset(table, 0, sizeof(*table));
    return Device().Read(0, table, sizeof(*table)) && PartitionTableEditor::HasMagic(*table);
}

std::unique_ptr<FatxResizeTable> DiskTarget::Table(int index)
{
    if (m_drive)
    {
        return index < 0 ? nullptr : std::make_unique<DiskTable>(*m_drive, m_size, index);
    }
    return std::make_unique<ImageTable>(m_file, index);
}

// ---- trim

std::string identify_string(const uint16_t *words, int count)
{
    std::string text;
    for (int i = 0; i < count; i++)
    {
        text += (char)(words[i] >> 8);
        text += (char)(words[i] & 0xFF);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\0'))
    {
        text.pop_back();
    }
    return text;
}
