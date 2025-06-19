// PhysicalDisk on Linux (see fatx_trim.hpp): a block device such as
// /dev/sdb, opened with O_DIRECT, and ATA commands through SG_IO's
// ATA PASS-THROUGH (16), which libata and most SATA bridges understand.

#include "fatx_trim.hpp"

#include <errno.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <scsi/sg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace
{

const unsigned char SCSI_ATA_PASS_THROUGH_16 = 0x85;
const unsigned char SCSI_CHECK_CONDITION = 0x02;
const unsigned int SG_DRIVER_SENSE = 0x08; // Sense data came back

// ATA PASS-THROUGH protocols
const unsigned char ATA_PROTOCOL_PIO_IN = 4;
const unsigned char ATA_PROTOCOL_PIO_OUT = 5;
const unsigned char ATA_PROTOCOL_DMA = 6;

const unsigned char ATA_STATUS_ERROR = 0x01;
const unsigned char ATA_RETURN_DESCRIPTOR = 0x09;

// The ATA status from the sense data: in the ATA Return descriptor
// (descriptor format), or in the fixed format's information field.
// -1 if there is none.
int ata_status(const unsigned char *sense, size_t length)
{
    if (length < 8)
    {
        return -1;
    }
    const unsigned char code = sense[0] & 0x7F;
    if (code == 0x72 || code == 0x73)
    {
        const size_t end = 8 + sense[7] < length ? 8 + sense[7] : length;
        for (size_t at = 8; at + 1 < end; at += 2 + sense[at + 1])
        {
            if (sense[at] == ATA_RETURN_DESCRIPTOR && at + 13 < end)
            {
                return sense[at + 13];
            }
        }
        return -1;
    }
    if (code == 0x70 || code == 0x71)
    {
        return sense[4]; // The information field: error, status, device, count
    }
    return -1;
}

} // namespace

void PhysicalDisk::Close()
{
    if (m_handle != -1)
    {
        close((int)m_handle);
        m_handle = -1;
    }
    free(m_buffer);
    m_buffer = NULL;
}

bool PhysicalDisk::Open(const char *path, bool write, unsigned long *error)
{
    // O_DSYNC: a write is on the disk when it returns, so the resize's journal
    // order holds. O_EXCL on a block device: refused while something has it,
    // a mounted volume included, like Windows refusing writes then.
    const int flags = O_CLOEXEC | O_DIRECT | (write ? O_RDWR | O_DSYNC | O_EXCL : O_RDONLY);
    int fd = open(path, flags);
    if (fd < 0 && errno == EINVAL)
    {
        // A file system without O_DIRECT (tmpfs): only for files, the tests
        fd = open(path, flags & ~(O_DIRECT | O_EXCL));
    }
    if (fd < 0)
    {
        *error = (unsigned long)errno;
        return false;
    }
    m_handle = fd;
    m_writable = write;

    void *buffer = NULL;
    if (posix_memalign(&buffer, PHYSICAL_DISK_BLOCK_BYTES, PHYSICAL_DISK_BUFFER_BYTES) != 0)
    {
        *error = (unsigned long)ENOMEM;
        return false;
    }
    m_buffer = (unsigned char *)buffer;

    struct stat info;
    if (fstat(fd, &info) != 0)
    {
        *error = (unsigned long)errno;
        return false;
    }
    if (S_ISBLK(info.st_mode))
    {
        uint64_t bytes = 0;
        if (ioctl(fd, BLKGETSIZE64, &bytes) != 0)
        {
            *error = (unsigned long)errno;
            return false;
        }
        m_size = bytes;
    }
    else
    {
        m_size = (uint64_t)info.st_size;
    }
    return true;
}

bool PhysicalDisk::Transfer(uint64_t begin, uint32_t whole, bool write)
{
    uint32_t done = 0;
    while (done < whole)
    {
        const ssize_t moved = write ? pwrite((int)m_handle, m_buffer + done, whole - done, (off_t)(begin + done))
                                    : pread((int)m_handle, m_buffer + done, whole - done, (off_t)(begin + done));
        if (moved < 0 && errno == EINTR)
        {
            continue;
        }
        if (moved <= 0)
        {
            return false;
        }
        done += (uint32_t)moved;
    }
    return true;
}

bool PhysicalDisk::Sync()
{
    // On a block device this also flushes the drive's write cache
    return m_writable && fsync((int)m_handle) == 0;
}

bool PhysicalDisk::Command(const unsigned char task[16], unsigned char *data, uint32_t length, bool data_out, bool dma, bool lba48)
{
    const unsigned char *previous = task;
    const unsigned char *current = task + 8;
    const unsigned char protocol = dma ? ATA_PROTOCOL_DMA : (data_out ? ATA_PROTOCOL_PIO_OUT : ATA_PROTOCOL_PIO_IN);

    unsigned char cdb[16];
    memset(cdb, 0, sizeof(cdb));
    cdb[0] = SCSI_ATA_PASS_THROUGH_16;
    cdb[1] = (unsigned char)((protocol << 1) | (lba48 ? 1 : 0));
    // CK_COND (status comes back as sense), T_DIR, BYT_BLK (counted in
    // blocks), T_LENGTH 2 (the count is in the sector count field)
    cdb[2] = (unsigned char)(0x20 | (data_out ? 0 : 0x08) | 0x04 | 0x02);
    cdb[3] = previous[0];
    cdb[4] = current[0];
    cdb[5] = previous[1];
    cdb[6] = current[1];
    cdb[7] = previous[2];
    cdb[8] = current[2];
    cdb[9] = previous[3];
    cdb[10] = current[3];
    cdb[11] = previous[4];
    cdb[12] = current[4];
    cdb[13] = current[5];
    cdb[14] = current[6];

    unsigned char sense[64];
    memset(sense, 0, sizeof(sense));
    sg_io_hdr_t io;
    memset(&io, 0, sizeof(io));
    io.interface_id = 'S';
    io.dxfer_direction = data_out ? SG_DXFER_TO_DEV : SG_DXFER_FROM_DEV;
    io.cmd_len = sizeof(cdb);
    io.cmdp = cdb;
    io.dxfer_len = length;
    io.dxferp = data;
    io.mx_sb_len = sizeof(sense);
    io.sbp = sense;
    io.timeout = 60 * 1000;
    if (ioctl((int)m_handle, SG_IO, &io) != 0)
    {
        return false; // Not a SCSI device
    }
    const unsigned int driver = io.driver_status & 0x0F;
    if (io.host_status != 0 || (driver != 0 && driver != SG_DRIVER_SENSE))
    {
        return false; // The connection refused it
    }
    if (io.status == 0)
    {
        return true;
    }
    if (io.status != SCSI_CHECK_CONDITION)
    {
        return false;
    }
    // With CK_COND the drive's status always comes back as sense data
    const int status = ata_status(sense, io.sb_len_wr);
    return status >= 0 && (status & ATA_STATUS_ERROR) == 0;
}
