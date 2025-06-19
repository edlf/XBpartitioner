// The drive App works on, and what it reads for its FilesystemCache
// (FilesystemReader).

#include "stdafx.h"
#include "xbpartitioner.h"
#include "app_internal.h"

// The selected drive, its tables and file systems
void App::LoadDrive()
{
    // Before any table editor: the drive decides where the backup table goes
    m_drive = m_hdd.ReadIdentify();
    m_tables.ReadDiskSize(m_drive.physical_4k);

    // Also starts the editor, from the table in use if the BIOS has the patch
    m_writer.StartFromTableInUse();

    m_tables.ReadDiskTables();

    m_filesystems.RefreshAll();

    // A full table: the last slot, as before
    const int free_slot = m_session.Edited().GetFirstAvailablePartitionSlot();
    m_main_screen.Select(free_slot >= 0 ? free_slot : XboxPartitionTableEntryCount - 1);
}

void App::SwitchDrive()
{
    if (m_session.Changes().Any())
    {
        static const LPCWSTR lines[] = {
            L"The partition table has changes that were not written.",
            L"They will be lost when you switch drives.",
        };
        if (!m_dialogs.ConfirmWarning(lines, ArrayLength(lines), L"Switch"))
        {
            return;
        }
    }

    m_drives.Select(m_drives.Other());
    LoadDrive();
    m_checks.CheckDrive();
}

// Only partitions in the table on disk are read
unsigned int App::ReadClusterSizeKb(int partition)
{
    return m_session.InUse().IsPartitionEnabled(partition) ? m_hdd.ReadClusterSizeKb(m_session.InUse().GetPartitionStart(partition)) : 0;
}

// Only partitions in the table on disk are read
bool App::ReadUsage(int partition, FatxUsage *usage)
{
    return m_session.InUse().IsPartitionEnabled(partition) && m_fsck.ReadUsage(partition, usage);
}
