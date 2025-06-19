#include "stdafx.h"
#include "disk_partition_device.h"
#include <stdio.h>

// Not in the XDK headers
static const NTSTATUS INVALID_PARAMETER_STATUS = (NTSTATUS)0xC000000DL;
static const NTSTATUS NO_SUCH_DEVICE_STATUS = (NTSTATUS)0xC000000EL;
static const NTSTATUS OBJECT_NAME_NOT_FOUND_STATUS = (NTSTATUS)0xC0000034L;

NTSTATUS DismountPartition(HardDrive drive, int partition)
{
    if (partition < 0 || partition >= (int)XboxPartitionTableEntryCount)
    {
        return INVALID_PARAMETER_STATUS;
    }

    char device[40];
    sprintf(device, "\\Device\\Harddisk%d\\Partition%d", (int)drive, partition + 1);
    ANSI_STRING path;
    RtlInitAnsiString(&path, device);
    const NTSTATUS status = IoDismountVolumeByName(&path);

    // The kernel doesn't know partitions added to the secondary drive since
    // the Xbox started, so nothing of them can be mounted
    const bool unknown_to_kernel = status == OBJECT_NAME_NOT_FOUND_STATUS || status == NO_SUCH_DEVICE_STATUS;
    return (drive == HARD_DRIVE_SECONDARY && unknown_to_kernel) ? 0 : status;
}
