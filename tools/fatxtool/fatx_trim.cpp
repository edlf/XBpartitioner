// See fatx_trim.hpp. Opening drives and sending them commands is in
// physical_disk_windows.cpp and physical_disk_linux.cpp.

#include "fatx_trim.hpp"
#include <string.h>

namespace
{

const unsigned char ATA_IDENTIFY_DEVICE = 0xEC;
const unsigned char ATA_DATA_SET_MANAGEMENT = 0x06;
const unsigned char ATA_DSM_TRIM = 0x01;

const uint64_t TRIM_ENTRY_MAX_SECTORS = 0xFFFF;
const uint32_t TRIM_ENTRIES_PER_BLOCK = HDD_SECTOR_SIZE / 8;

} // namespace

bool FatxFreeRanges(FatxReader &reader, uint64_t partition_bytes, std::vector<FatxRange> *ranges, FatxCheckResult *check)
{
    ranges->clear();
    FatxCheck(reader, partition_bytes, check);
    if (check->status != FATX_CHECK_DONE || check->errors > 0)
    {
        return false;
    }

    const FatxLayout &layout = check->layout;
    const uint32_t cluster_bytes = check->cluster_bytes;
    std::vector<unsigned char> chunk(0x10000);
    uint64_t chunk_offset = ~0ULL;
    uint64_t run_first = 0; // Start of the current free run, or 0
    for (uint64_t cluster = 1; cluster <= layout.cluster_limit; cluster++)
    {
        bool free_cluster = false;
        if (cluster < layout.cluster_limit)
        {
            const uint64_t byte = cluster * layout.bytes_per_entry;
            const uint64_t offset = byte - byte % chunk.size();
            if (offset != chunk_offset)
            {
                const uint64_t left = layout.bytes_per_fat - offset;
                const uint32_t length = (uint32_t)(left < chunk.size() ? left : chunk.size());
                if (!reader.Read(FATX_HEADER_BYTES + offset, chunk.data(), length))
                {
                    return false;
                }
                chunk_offset = offset;
            }
            uint32_t value = 0;
            memcpy(&value, chunk.data() + (byte - offset), layout.bytes_per_entry);
            free_cluster = (value == FATX_FAT_FREE);
        }

        if (free_cluster && run_first == 0)
        {
            run_first = cluster;
        }
        else if (!free_cluster && run_first != 0)
        {
            FatxRange range;
            range.offset = layout.data_offset + (run_first - 1) * cluster_bytes;
            range.length = (cluster - run_first) * cluster_bytes;
            ranges->push_back(range);
            run_first = 0;
        }
    }
    return true;
}

PhysicalDisk::PhysicalDisk() : m_handle(-1), m_writable(false), m_size(0), m_buffer(NULL)
{
}

PhysicalDisk::~PhysicalDisk()
{
    Close();
}

void PhysicalDisk::Blocks(uint64_t offset, uint32_t length, uint64_t *begin, uint32_t *skip, uint32_t *part, uint32_t *whole) const
{
    *begin = offset - offset % PHYSICAL_DISK_BLOCK_BYTES;
    *skip = (uint32_t)(offset - *begin);
    *part = PHYSICAL_DISK_BUFFER_BYTES - *skip;
    *part = (*part < length) ? *part : length;
    *whole = (*skip + *part + PHYSICAL_DISK_BLOCK_BYTES - 1) / PHYSICAL_DISK_BLOCK_BYTES * PHYSICAL_DISK_BLOCK_BYTES;
    // The last block may be cut short by the end of the disk: whole sectors to there
    if (*begin + *whole > m_size && m_size > *begin)
    {
        const uint64_t to_end = (m_size - *begin + HDD_SECTOR_SIZE - 1) / HDD_SECTOR_SIZE * HDD_SECTOR_SIZE;
        if (to_end >= *skip + *part && to_end < *whole)
        {
            *whole = (uint32_t)to_end;
        }
    }
}

bool PhysicalDisk::Read(uint64_t offset, void *buffer, uint32_t length)
{
    unsigned char *out = (unsigned char *)buffer;
    while (length > 0)
    {
        uint64_t begin;
        uint32_t skip, part, whole;
        Blocks(offset, length, &begin, &skip, &part, &whole);
        if (!Transfer(begin, whole, false))
        {
            return false;
        }
        memcpy(out, m_buffer + skip, part);
        out += part;
        offset += part;
        length -= part;
    }
    return true;
}

bool PhysicalDisk::Write(uint64_t offset, const void *buffer, uint32_t length)
{
    if (!m_writable)
    {
        return false;
    }
    const unsigned char *in = (const unsigned char *)buffer;
    while (length > 0)
    {
        uint64_t begin;
        uint32_t skip, part, whole;
        Blocks(offset, length, &begin, &skip, &part, &whole);
        // Partly covered blocks keep the rest of what's on the disk
        if ((skip != 0 || part != whole) && !Transfer(begin, whole, false))
        {
            return false;
        }
        memcpy(m_buffer + skip, in, part);
        if (!Transfer(begin, whole, true))
        {
            return false;
        }
        in += part;
        offset += part;
        length -= part;
    }
    return true;
}

bool PhysicalDisk::Identify(uint16_t identify[256])
{
    unsigned char task[16];
    memset(task, 0, sizeof(task));
    task[8 + 1] = 1; // Sector count: on Linux it says how much data comes back
    task[8 + 6] = ATA_IDENTIFY_DEVICE;
    memset(m_buffer, 0, HDD_SECTOR_SIZE);
    if (!Command(task, m_buffer, HDD_SECTOR_SIZE, false, false, false))
    {
        return false;
    }
    memcpy(identify, m_buffer, HDD_SECTOR_SIZE);
    return true;
}

bool PhysicalDisk::Trim(const std::vector<FatxRange> &ranges, uint32_t max_blocks, FatxProgress *progress)
{
    // Each entry: 48 bit LBA, 16 bit sector count
    std::vector<uint64_t> entries;
    for (const FatxRange &range : ranges)
    {
        uint64_t lba = range.offset / HDD_SECTOR_SIZE;
        uint64_t sectors = range.length / HDD_SECTOR_SIZE;
        while (sectors > 0)
        {
            const uint64_t count = (sectors < TRIM_ENTRY_MAX_SECTORS) ? sectors : TRIM_ENTRY_MAX_SECTORS;
            entries.push_back((lba & 0xFFFFFFFFFFFFULL) | (count << 48));
            lba += count;
            sectors -= count;
        }
    }

    // Stay small; some drives overstate what they accept
    max_blocks = (max_blocks < 1) ? 1 : (max_blocks > 8 ? 8 : max_blocks);
    const size_t per_command = (size_t)max_blocks * TRIM_ENTRIES_PER_BLOCK;
    for (size_t first = 0; first < entries.size(); first += per_command)
    {
        const size_t count = (entries.size() - first < per_command) ? entries.size() - first : per_command;
        const uint32_t blocks = (uint32_t)((count + TRIM_ENTRIES_PER_BLOCK - 1) / TRIM_ENTRIES_PER_BLOCK);
        memset(m_buffer, 0, blocks * HDD_SECTOR_SIZE); // Unused entries are ignored
        memcpy(m_buffer, &entries[first], count * sizeof(uint64_t));

        unsigned char task[16];
        memset(task, 0, sizeof(task));
        task[1] = (unsigned char)(blocks >> 8);   // Count, high byte
        task[8 + 0] = ATA_DSM_TRIM;               // Features
        task[8 + 1] = (unsigned char)blocks;      // Count, in 512 byte blocks
        task[8 + 5] = 0x40;                       // LBA mode
        task[8 + 6] = ATA_DATA_SET_MANAGEMENT;
        if (!Command(task, m_buffer, blocks * HDD_SECTOR_SIZE, true, true, true))
        {
            return false;
        }
        if (progress != NULL)
        {
            progress->Update((int)((first + count) * 100 / entries.size()));
        }
    }
    return true;
}
