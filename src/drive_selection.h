#ifndef DRIVE_SELECTION_H_
#define DRIVE_SELECTION_H_

#include "partition.hpp"

// Numbered as in the kernel's \Device\HarddiskN. Only BIOSes with dual hard
// drive support (Cerbios 2.4.2 and newer) have the secondary one.
enum HardDrive
{
    HARD_DRIVE_PRIMARY = 0,
    HARD_DRIVE_SECONDARY = 1,
    HARD_DRIVE_COUNT
};

// Where the running program (and D:) is
struct LaunchLocation
{
    HardDrive drive;
    int partition; // Table index, -1 if a DVD or unknown
};

// From the running xbe's path, e.g. \Device\Harddisk0\Partition6\Apps\XBP\default.xbe
LaunchLocation ParseLaunchPath(const char *path, size_t length);

// The hard drive everything works on, and where this program is relative to it
class DriveSelection
{
  public:
    // Starts on the primary drive
    explicit DriveSelection(const LaunchLocation &launch) : m_selected(HARD_DRIVE_PRIMARY), m_launch(launch)
    {
    }

    HardDrive Selected() const
    {
        return m_selected;
    }
    bool IsSecondary() const
    {
        return m_selected == HARD_DRIVE_SECONDARY;
    }
    HardDrive Other() const
    {
        return IsSecondary() ? HARD_DRIVE_PRIMARY : HARD_DRIVE_SECONDARY;
    }
    void Select(HardDrive drive)
    {
        m_selected = drive;
    }

    bool IsLaunchLocationKnown() const
    {
        return m_launch.partition >= 0;
    }
    // The partition this program runs from, -1 if it isn't on the selected drive
    int LaunchPartition() const
    {
        return m_launch.drive == m_selected ? m_launch.partition : -1;
    }

  private:
    HardDrive m_selected;
    const LaunchLocation m_launch;
};

#endif // DRIVE_SELECTION_H_
