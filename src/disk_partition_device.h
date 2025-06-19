#ifndef DISK_PARTITION_DEVICE_H_
#define DISK_PARTITION_DEVICE_H_

#include <xtl.h>
#include "Undocumented.h"
#include "fatx_check.hpp"
#include "hdd_access.h"

// One partition, accessed through the whole-disk device
class DiskPartitionDevice : public FatxDevice
{
  public:
    DiskPartitionDevice(HardDrive drive, ULONGLONG start_lba, bool writable)
        : m_base(start_lba * HDD_SECTOR_SIZE), m_disk(NULL), m_writable(writable)
    {
        const ACCESS_MASK access = SYNCHRONIZE | GENERIC_READ | (writable ? GENERIC_WRITE : 0);
        if (!NT_SUCCESS(OpenWholeDisk(drive, &m_disk, access)))
        {
            m_disk = NULL;
        }
    }

    ~DiskPartitionDevice()
    {
        if (m_disk != NULL)
        {
            NtClose(m_disk);
        }
    }

    bool Read(uint64_t offset, void *buffer, uint32_t length)
    {
        if (m_disk == NULL)
        {
            return false;
        }
        LARGE_INTEGER position;
        position.QuadPart = m_base + offset;
        IO_STATUS_BLOCK status_block;
        const NTSTATUS status = NtReadFile(m_disk, NULL, NULL, NULL, &status_block, buffer, length, &position);
        return TransferredAll(status, status_block, length);
    }

    // One of the Xbox's own hard drives
    FatxMedium Medium() const
    {
        return FATX_MEDIUM_HARD_DRIVE;
    }

    bool Write(uint64_t offset, const void *buffer, uint32_t length)
    {
        if (m_disk == NULL || !m_writable)
        {
            return false;
        }
        LARGE_INTEGER position;
        position.QuadPart = m_base + offset;
        IO_STATUS_BLOCK status_block;
        const NTSTATUS status = NtWriteFile(m_disk, NULL, NULL, NULL, &status_block, (PVOID)buffer, length, &position);
        return TransferredAll(status, status_block, length);
    }

    // Past the drive's write cache, so the resize journal's order holds after
    // a power cut. Nothing to flush on a read only device.
    bool Sync()
    {
        if (!m_writable)
        {
            return true;
        }
        if (m_disk == NULL)
        {
            return false;
        }
        IO_STATUS_BLOCK status_block;
        return NT_SUCCESS(NtFlushBuffersFile(m_disk, &status_block));
    }

  private:
    ULONGLONG m_base;
    HANDLE m_disk;
    bool m_writable;
};

// So the kernel mounts it again with its new size or file system
NTSTATUS DismountPartition(HardDrive drive, int partition);

#endif // DISK_PARTITION_DEVICE_H_
