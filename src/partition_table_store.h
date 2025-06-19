#ifndef PARTITION_TABLE_STORE_H_
#define PARTITION_TABLE_STORE_H_

#include "hdd_access.h"
#include "partition.hpp"
#include "settings.h"

enum BackupStatus
{
    BACKUP_NOT_USED = 0,    // No backup location: no patch, unknown size, or stock 8GB drive
    BACKUP_MISSING,         // Location known but no valid table there
    BACKUP_FOUND,
    BACKUP_FOUND_LEGACY,    // At the old location (last sector) on a 512e drive
    BACKUP_OVERLAPPED,      // The last partition covers the backup sector
    BACKUP_OVERLAPPED_MATCH // Covered, but holds a valid copy of the table
};

// A table checked for writing, and where it goes (see App::PlanTableWrite)
struct TableWritePlan
{
    bool writable; // False: it must not be written, or nothing the BIOS reads could be
    XboxPartitionTable table;
    bool backup_possible;
    bool write_main; // Sector 0 too; only a Titan BIOS may leave it out
};

// What writing the partition tables did
struct TableWriteOutcome
{
    bool written;        // Every requested sector was written
    bool main_written;   // False while written: the backup only (Titan BIOS)
    bool backup_written; // Also true when written is false: only the backup made it
    bool error_shown;    // The failure was already explained to the user
    bool flushed;        // What was written is past the drive's cache

    static TableWriteOutcome NotWritten()
    {
        TableWriteOutcome outcome = {false, false, false, false, true};
        return outcome;
    }

    static TableWriteOutcome ErrorShown()
    {
        TableWriteOutcome outcome = {false, false, false, true, true};
        return outcome;
    }
};

// The selected drive's partition tables as they are: the disk's size and table
// mode, the table in use and the ones on disk, and writing them. No dialogs
// and no editor, so a worker thread can write through it.
//
// With the LBA48 patch the primary drive's table in use is the kernel's, in its
// memory. The patch says nothing about the secondary drive's: there sector 0
// counts as in use, and the BIOS only sees a new table after a restart.
class PartitionTableStore
{
  public:
    PartitionTableStore(HddAccess &hdd, const DriveSelection &drives);

    // After selecting a drive, before any table: physical_4k decides where the
    // backup goes
    void ReadDiskSize(bool physical_4k);
    // The table in use, zeroed without the LBA48 patch. The patch version
    // and the table mode only change when the patch is found.
    bool ReadTableInUse(const Settings &settings);
    // The main and backup tables on disk, after the one in use
    void ReadDiskTables();

    ULONGLONG TotalSectors() const
    {
        return m_total_sectors;
    }
    bool Physical4k() const
    {
        return m_physical_4k;
    }
    // LBA48 v4 tables (48 bit LBAs); false on v3, also with force_lba48_v3
    bool FullLba48() const
    {
        return m_full_lba48;
    }
    DWORD Lba48Version() const
    {
        return m_patch.version;
    }
    bool HasLba48Patch() const
    {
        return m_patch.present;
    }
    // The table in use is the kernel's own: patched, and not the secondary drive
    bool HasKernelTable() const
    {
        return HasLba48Patch() && !OnSecondaryDrive();
    }
    // False if the secondary drive couldn't be read: TableInUse() is empty
    // then, though the drive may not be, and nothing gets written
    bool IsTableInUseKnown() const
    {
        return m_in_use_known;
    }
    const XboxPartitionTable &TableInUse() const
    {
        return m_in_use;
    }
    bool OnSecondaryDrive() const
    {
        return m_drives.IsSecondary();
    }
    // The secondary drive's table was written: until a restart the BIOS uses
    // the old one, which would put data in the wrong place
    bool RestartNeeded() const
    {
        return m_restart_needed;
    }
    const XboxPartitionTable &MainTable() const
    {
        return m_main;
    }
    const XboxPartitionTable &BackupTable() const
    {
        return m_backup;
    }
    BackupStatus Backup() const
    {
        return m_backup_status;
    }
    // Marked as a secondary drive's, but on the primary one
    bool IsMainTableOfOtherDrive() const;
    bool IsMainTableUsable() const;
    bool IsBackupTableUsable() const;

    // Titan patched BIOS (it only uses the backup table): the user said so,
    // or the backup has Titan's version
    bool TitanBios() const
    {
        return m_titan_bios;
    }
    void SetTitanBios(bool titan_bios)
    {
        m_titan_bios = titan_bios;
    }

    // An editor for a table on this disk, in this mode
    PartitionTableEditor Manipulate(const XboxPartitionTable &table) const;
    // The stock layout on this disk
    PartitionTableEditor StockLayout() const;

    // Only with the patch: without it the BIOS doesn't see the whole disk
    bool FindPartitionPastEnd(const PartitionTableEditor &table, int *partition) const;
    // Not writable if it must not be written (also without the magic); callers
    // explain why beforehand. Sector 0 is always a target here.
    TableWritePlan Prepare(const XboxPartitionTable &table) const;
    // To the disk, and to the kernel if it has this drive's table. Re-read the
    // tables afterwards.
    TableWriteOutcome Write(const XboxPartitionTable &table, bool write_main);

  private:
    // False, with an empty table, if the drive couldn't be read
    bool ReadSecondaryTable(XboxPartitionTable *table) const;
    bool FindStockFileSystems(bool *found) const;
    XboxPartitionTable ReadMainTable() const;
    XboxPartitionTable ReadBackupTable();
    // Sizes are only checked against the disk with the patch (else 28 bit)
    ULONGLONG UsableCheckSize() const;

    HddAccess &m_hdd;
    const DriveSelection &m_drives;
    ULONGLONG m_total_sectors;
    bool m_physical_4k;
    bool m_full_lba48;
    Lba48Patch m_patch;
    XboxPartitionTable m_in_use;
    bool m_in_use_known;
    XboxPartitionTable m_main;
    XboxPartitionTable m_backup;
    BackupStatus m_backup_status;
    bool m_titan_bios;
    bool m_restart_needed;
};

#endif // PARTITION_TABLE_STORE_H_
