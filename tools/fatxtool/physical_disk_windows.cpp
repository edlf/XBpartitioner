// PhysicalDisk on Windows (see fatx_trim.hpp)

// Lean, because the full windows.h pulls in <winioctl.h>, which would pick
// up the Xbox version in src\. The definitions needed are below.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "fatx_trim.hpp"
#include <string.h>

namespace
{

const DWORD IOCTL_DISK_GET_LENGTH = 0x0007405C;          // IOCTL_DISK_GET_LENGTH_INFO
const DWORD IOCTL_ATA_PASS_THROUGH_DIRECT_ = 0x0004D030; // IOCTL_ATA_PASS_THROUGH_DIRECT

const USHORT ATA_FLAG_DRDY_REQUIRED = 0x01;
const USHORT ATA_FLAG_DATA_IN = 0x02;
const USHORT ATA_FLAG_DATA_OUT = 0x04;
const USHORT ATA_FLAG_48BIT = 0x08;
const USHORT ATA_FLAG_USE_DMA = 0x10;

// ATA_PASS_THROUGH_DIRECT from ntddscsi.h
typedef struct
{
    USHORT Length;
    USHORT AtaFlags;
    UCHAR PathId;
    UCHAR TargetId;
    UCHAR Lun;
    UCHAR ReservedAsUchar;
    ULONG DataTransferLength;
    ULONG TimeOutValue;
    ULONG ReservedAsUlong;
    PVOID DataBuffer;
    UCHAR PreviousTaskFile[8]; // High bytes of a 48 bit command
    UCHAR CurrentTaskFile[8];  // Features, count, LBA, device, command; status on return
} AtaPassThroughDirect;

const UCHAR ATA_STATUS_ERROR = 0x01;

HANDLE handle_of(intptr_t handle)
{
    return (HANDLE)handle;
}

} // namespace

void PhysicalDisk::Close()
{
    if (m_handle != -1)
    {
        CloseHandle(handle_of(m_handle));
        m_handle = -1;
    }
    if (m_buffer != NULL)
    {
        VirtualFree(m_buffer, 0, MEM_RELEASE);
        m_buffer = NULL;
    }
}

bool PhysicalDisk::Open(const char *path, bool write, unsigned long *error)
{
    // Write through: a write is on the disk when it returns, so the resize's
    // journal order holds
    const DWORD flags = FILE_FLAG_NO_BUFFERING | (write ? FILE_FLAG_WRITE_THROUGH : 0);
    HANDLE handle = CreateFileA(path, GENERIC_READ | (write ? GENERIC_WRITE : 0), FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, flags, NULL);
    if (handle == INVALID_HANDLE_VALUE)
    {
        *error = GetLastError();
        return false;
    }
    m_handle = (intptr_t)handle;
    m_writable = write;

    LARGE_INTEGER length;
    DWORD returned = 0;
    m_buffer = (unsigned char *)VirtualAlloc(NULL, PHYSICAL_DISK_BUFFER_BYTES, MEM_COMMIT, PAGE_READWRITE);
    if (m_buffer == NULL)
    {
        *error = GetLastError();
        return false;
    }
    // A file has no disk length
    if (!DeviceIoControl(handle, IOCTL_DISK_GET_LENGTH, NULL, 0, &length, sizeof(length), &returned, NULL) && !GetFileSizeEx(handle, &length))
    {
        *error = GetLastError();
        return false;
    }
    m_size = (uint64_t)length.QuadPart;
    return true;
}

bool PhysicalDisk::Transfer(uint64_t begin, uint32_t whole, bool write)
{
    LARGE_INTEGER position;
    position.QuadPart = (LONGLONG)begin;
    DWORD done = 0;
    if (!SetFilePointerEx(handle_of(m_handle), position, NULL, FILE_BEGIN))
    {
        return false;
    }
    const BOOL ok = write ? WriteFile(handle_of(m_handle), m_buffer, whole, &done, NULL) : ReadFile(handle_of(m_handle), m_buffer, whole, &done, NULL);
    return ok && done == whole;
}

bool PhysicalDisk::Sync()
{
    return m_writable && FlushFileBuffers(handle_of(m_handle)) != FALSE;
}

bool PhysicalDisk::Command(const unsigned char task[16], unsigned char *data, uint32_t length, bool data_out, bool dma, bool lba48)
{
    AtaPassThroughDirect command;
    memset(&command, 0, sizeof(command));
    command.Length = sizeof(command);
    command.AtaFlags = ATA_FLAG_DRDY_REQUIRED | (data_out ? ATA_FLAG_DATA_OUT : ATA_FLAG_DATA_IN) | (dma ? ATA_FLAG_USE_DMA : 0) | (lba48 ? ATA_FLAG_48BIT : 0);
    command.DataTransferLength = length;
    command.TimeOutValue = 60;
    command.DataBuffer = data;
    memcpy(command.PreviousTaskFile, task, 8);
    memcpy(command.CurrentTaskFile, task + 8, 8);

    DWORD returned = 0;
    if (!DeviceIoControl(handle_of(m_handle), IOCTL_ATA_PASS_THROUGH_DIRECT_, &command, sizeof(command), &command, sizeof(command), &returned, NULL))
    {
        return false;
    }
    return (command.CurrentTaskFile[6] & ATA_STATUS_ERROR) == 0;
}
