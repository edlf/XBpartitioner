#ifndef HDD_ACCESS_H_
#define HDD_ACCESS_H_

#include <xtl.h>
#include "Undocumented.h"
#include "drive_selection.h"
#include "partition.hpp"

// From ATA IDENTIFY DEVICE
struct DriveInfo
{
    bool identify_ok; // false: IDENTIFY failed, the rest is empty
    wchar_t model[41];
    wchar_t firmware[9];
    ULONGLONG native_sectors; // Independent of the BIOS
    unsigned int physical_sector_size;
    bool physical_4k;           // 512e drive
    unsigned int rotation_rate; // 1: SSD, 0: not reported, else rpm
    bool trim;                  // Drive supports TRIM (the Xbox can't send it)
};

// What an LBA48 patched kernel reports about itself
struct Lba48Patch
{
    bool present;
    DWORD version;
    // The table the kernel uses, in its memory: writing it changes the
    // partitions at once
    XboxPartitionTable *kernel_table;
};

// The partition table sectors one write updates; NULL leaves one alone
struct TableSectorWrite
{
    const XboxPartitionTable *backup;
    ULONGLONG backup_lba;
    const XboxPartitionTable *main; // Sector 0
};

// Which of the requested sectors were written
struct TableSectorsWritten
{
    bool backup;
    bool main;
    bool flushed; // Past the drive's write cache; some drives refuse to
};

// A synchronous read or write that succeeded and moved every byte asked for
inline bool TransferredAll(NTSTATUS status, const IO_STATUS_BLOCK &status_block, ULONG length)
{
    return NT_SUCCESS(status) && status_block.Information == length;
}

// A drive's whole disk device (Partition0), shared, synchronous
NTSTATUS OpenWholeDisk(HardDrive drive, HANDLE *handle, ACCESS_MASK access);

// The selected hard drive through the kernel: what it is, the LBA48 patch, and
// reading and writing sectors. Every call opens the disk again.
class HddAccess
{
  public:
    explicit HddAccess(const DriveSelection &drives);

    // Whether the BIOS found a second hard drive
    bool HasSecondaryDrive();

    // From the kernel's geometry, which the BIOS decides. 0 if unknown.
    ULONGLONG ReadSizeInSectors();
    // On failure, or if the primary drive answers for the secondary one,
    // identify_ok is false and the drive counts as plain 512 byte
    DriveInfo ReadIdentify();
    // Not present without a patched kernel (or an unknown one). Always asked
    // through the primary drive: its table is the one the kernel's memory holds.
    Lba48Patch ReadLba48Patch();

    // Cleared first; false if it couldn't be read
    bool ReadSector(ULONGLONG lba, BYTE *sector);
    // A failed read (false) gives a table without magic
    bool ReadTableAt(ULONGLONG lba, XboxPartitionTable *table);
    // The first 4 bytes of a partition; false if they couldn't be read
    bool ReadFatxSignature(ULONGLONG partition_start, uint32_t *signature);
    // From the FATX header in a partition's first sector. 0 if not
    // formatted, unreadable or an odd size.
    unsigned int ReadClusterSizeKb(ULONGLONG partition_start);
    // The backup first: if it fails, sector 0 isn't written
    TableSectorsWritten WriteTableSectors(const TableSectorWrite &write);

  private:
    static ULONGLONG ReadSizeOf(HardDrive drive);
    NTSTATUS OpenSelected(HANDLE *handle, ACCESS_MASK access) const;

    const DriveSelection &m_drives;
};

#endif // HDD_ACCESS_H_
