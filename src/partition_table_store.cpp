#include "stdafx.h"
#include "partition_table_store.h"
#include "array_length.h"
#include "fatx_resize.hpp"
#include "partition_format.h"
#include <string.h>

PartitionTableStore::PartitionTableStore(HddAccess &hdd, const DriveSelection &drives)
    : m_hdd(hdd), m_drives(drives), m_total_sectors(0), m_physical_4k(false), m_full_lba48(false), m_in_use_known(true),
      m_backup_status(BACKUP_NOT_USED), m_titan_bios(false), m_restart_needed(false)
{
    memset(&m_patch, 0, sizeof(m_patch));
    memset(&m_in_use, 0, sizeof(m_in_use));
    memset(&m_main, 0, sizeof(m_main));
    memset(&m_backup, 0, sizeof(m_backup));
}

void PartitionTableStore::ReadDiskSize(bool physical_4k)
{
    m_total_sectors = m_hdd.ReadSizeInSectors();
    m_physical_4k = physical_4k;
}

bool PartitionTableStore::ReadTableInUse(const Settings &settings)
{
    memset(&m_in_use, 0, sizeof(m_in_use));
    // Asked until found: it can't change while the Xbox runs
    if (!m_patch.present)
    {
        m_patch = m_hdd.ReadLba48Patch();
    }
    if (!m_patch.present)
    {
        return false;
    }

    // force_lba48_v3: as if the BIOS were v3
    m_full_lba48 = (m_patch.version > 3) && !settings.ForceLba48V3();
    if (m_drives.IsSecondary())
    {
        m_in_use_known = ReadSecondaryTable(&m_in_use);
        return true;
    }
    m_in_use_known = true;
    memcpy(&m_in_use, m_patch.kernel_table, sizeof(XboxPartitionTable));
    return true;
}

void PartitionTableStore::ReadDiskTables()
{
    m_main = ReadMainTable();
    // After the main one: an overlapped backup must match it
    m_backup = ReadBackupTable();
}

bool PartitionTableStore::IsMainTableOfOtherDrive() const
{
    return !m_drives.IsSecondary() && PartitionTableEditor::HasMagic(m_main) && m_main.Version == XBOX_TABLE_VERSION_SECONDARY;
}

bool PartitionTableStore::IsMainTableUsable() const
{
    return PartitionTableEditor::IsTableUsable(m_main, UsableCheckSize());
}

bool PartitionTableStore::IsBackupTableUsable() const
{
    return PartitionTableEditor::IsTableUsable(m_backup, UsableCheckSize());
}

PartitionTableEditor PartitionTableStore::Manipulate(const XboxPartitionTable &table) const
{
    return PartitionTableEditor(table, m_total_sectors, m_full_lba48, m_physical_4k);
}

PartitionTableEditor PartitionTableStore::StockLayout() const
{
    return PartitionTableEditor(m_total_sectors, m_full_lba48, m_physical_4k);
}

TableWritePlan PartitionTableStore::Prepare(const XboxPartitionTable &table) const
{
    TableWritePlan plan;
    memset(&plan, 0, sizeof(plan));
    plan.write_main = true;

    // Sector 0 says how its LBAs are stored: v4, or v3 (also with force_lba48_v3).
    // Cerbios marks the secondary drive's, which is always v4.
    plan.table = table;
    plan.table.Version = m_drives.IsSecondary() ? XBOX_TABLE_VERSION_SECONDARY : PartitionTableEditor::VersionFor(m_full_lba48);

    // Without a known disk size or table in use the layout can't be trusted.
    // Without the magic Manipulate() would check the stock layout instead of
    // what gets written.
    if (m_total_sectors == 0 || !m_in_use_known || !PartitionTableEditor::HasMagic(plan.table))
    {
        return plan;
    }

    const PartitionTableEditor to_write = Manipulate(plan.table);
    int reserved = 0;
    int first = 0;
    int second = 0;
    int past_end = 0;
    // One that already ends past the drive may stay: a resize writes the table
    // before the partitions after it are fixed
    const bool adds_past_end = HasLba48Patch() && to_write.FindNewPartitionPastEnd(Manipulate(m_in_use), &past_end);
    if (to_write.FindPartitionBeforeUsableStart(&reserved) || to_write.FindConflict(&first, &second) || adds_past_end)
    {
        return plan;
    }

    // No backup without an lba48 patch (the size is the 28 bit one), without
    // room for it, or when the last partition covers its sector
    plan.backup_possible = HasLba48Patch() && (to_write.GetBackupTableLba() != 0) && !to_write.OverlapsBackupTable();
    plan.writable = true;
    return plan;
}

bool PartitionTableStore::FindPartitionPastEnd(const PartitionTableEditor &table, int *partition) const
{
    return HasLba48Patch() && table.FindPartitionPastEnd(partition);
}

TableWriteOutcome PartitionTableStore::Write(const XboxPartitionTable &table, bool write_main)
{
    const TableWritePlan plan = Prepare(table);
    const bool write_backup = plan.backup_possible;
    if (!plan.writable || (!write_backup && !write_main))
    {
        return TableWriteOutcome::NotWritten();
    }

    XboxPartitionTable backup = plan.table;
    if (m_titan_bios)
    {
        backup.Version = XBOX_TABLE_VERSION_TITAN;
    }

    const TableSectorWrite sectors = {write_backup ? &backup : NULL, Manipulate(plan.table).GetBackupTableLba(), write_main ? &plan.table : NULL};
    const TableSectorsWritten sectors_written = m_hdd.WriteTableSectors(sectors);
    TableWriteOutcome outcome = TableWriteOutcome::NotWritten();
    outcome.main_written = sectors_written.main;
    outcome.backup_written = sectors_written.backup;
    outcome.flushed = sectors_written.flushed;
    outcome.written = (outcome.main_written || !write_main) && (outcome.backup_written || !write_backup);
    // Also after a failure: sector 0 may have changed all the same
    m_restart_needed = m_restart_needed || (m_drives.IsSecondary() && write_main);

    // The kernel gets the copy its BIOS reads, once that copy is on disk;
    // TableInUse() catches up when re-read
    const bool kernel_copy_written = m_titan_bios ? outcome.backup_written : outcome.main_written;
    if (kernel_copy_written && HasKernelTable())
    {
        memcpy(m_patch.kernel_table, m_titan_bios ? &backup : &plan.table, sizeof(XboxPartitionTable));
    }
    return outcome;
}

// Without a table: the stock layout if its file systems are there, as original
// Xbox drives have none. Else empty, so every partition added to a new drive
// counts as new and gets formatted.
bool PartitionTableStore::ReadSecondaryTable(XboxPartitionTable *table) const
{
    const bool table_read = m_hdd.ReadTableAt(0, table);
    if (PartitionTableEditor::HasMagic(*table))
    {
        return true;
    }

    bool has_stock_layout = false;
    const bool readable = table_read && FindStockFileSystems(&has_stock_layout);
    *table = (readable && has_stock_layout) ? StockLayout().GetPartitionTable() : PartitionTableEditor::EmptyTable();
    return readable;
}

// At C's and E's stock starts. False if the drive couldn't be read.
bool PartitionTableStore::FindStockFileSystems(bool *found) const
{
    static const ULONGLONG starts[] = {XBOX_SYSPART_LBA_START, XBOX_DATAPART_LBA_START};
    *found = false;
    for (size_t i = 0; i < ArrayLength(starts); i++)
    {
        uint32_t signature = 0;
        if (starts[i] < m_total_sectors && !m_hdd.ReadFatxSignature(starts[i], &signature))
        {
            return false;
        }
        *found = *found || signature == FATX_signature || signature == FATX_RESIZING_SIGNATURE;
    }
    return true;
}

XboxPartitionTable PartitionTableStore::ReadMainTable() const
{
    XboxPartitionTable table;
    memset(&table, 0, sizeof(table));
    if (m_total_sectors > 0)
    {
        m_hdd.ReadTableAt(0, &table);
    }
    return table;
}

// Where the backup is depends on the disk; which sectors hold partition data,
// on the table in use
XboxPartitionTable PartitionTableStore::ReadBackupTable()
{
    XboxPartitionTable table;
    memset(&table, 0, sizeof(table));

    // Without a patch the "last sector" may be mid disk (28 bit size)
    const PartitionTableEditor in_use = Manipulate(m_in_use);
    if (in_use.GetBackupTableLba() == 0 || !HasLba48Patch())
    {
        m_backup_status = BACKUP_NOT_USED;
        return table;
    }

    const bool backup_overlapped = in_use.OverlapsBackupTable();
    m_hdd.ReadTableAt(in_use.GetBackupTableLba(), &table);
    if (!backup_overlapped && PartitionTableEditor::HasMagic(table))
    {
        m_backup_status = BACKUP_FOUND;
        return table;
    }

    // This sector belongs to a partition, but other tools put a backup here.
    // If it matches the table in use, the block holds no data (see
    // App::OfferShrinkForBackup()).
    if (backup_overlapped && PartitionTableEditor::IsTableUsable(table, m_total_sectors) &&
        PartitionTableEditor::IsTableUsable(m_main, m_total_sectors) && SameTableButVersion(table, m_main) &&
        SameTableButVersion(table, m_in_use))
    {
        m_backup_status = BACKUP_OVERLAPPED_MATCH;
        return table;
    }
    memset(&table, 0, sizeof(table));

    // Older builds put the backup in the last sector, also on 512e drives:
    // read only fallback, the next write uses the new place
    m_backup_status = backup_overlapped ? BACKUP_OVERLAPPED : BACKUP_MISSING;
    const uint64_t last_sector_lba = in_use.GetLastSectorLba();
    if (last_sector_lba != in_use.GetBackupTableLba() && !in_use.OverlapsSector(last_sector_lba))
    {
        m_hdd.ReadTableAt(last_sector_lba, &table);
        if (PartitionTableEditor::HasMagic(table))
        {
            m_backup_status = BACKUP_FOUND_LEGACY;
        }
    }
    return table;
}

ULONGLONG PartitionTableStore::UsableCheckSize() const
{
    return HasLba48Patch() ? m_total_sectors : 0;
}
