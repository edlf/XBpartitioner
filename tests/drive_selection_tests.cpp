// DriveSelection: the drive being worked on, and where the program runs from

#include <gtest/gtest.h>
#include <string>
#include "drive_selection.h"

namespace
{

const int F = XBOX_STANDARD_PARTITION_COUNT;

LaunchLocation Parse(const std::string &path)
{
    return ParseLaunchPath(path.c_str(), path.size());
}

DriveSelection LaunchedFrom(HardDrive drive, int partition)
{
    const LaunchLocation launch = {drive, partition};
    return DriveSelection(launch);
}

} // namespace

TEST(ParseLaunchPath, FindsThePartitionOnThePrimaryDrive)
{
    const LaunchLocation launch = Parse("\\Device\\Harddisk0\\Partition6\\Apps\\XBP\\default.xbe");
    EXPECT_EQ(launch.drive, HARD_DRIVE_PRIMARY);
    EXPECT_EQ(launch.partition, F);
}

TEST(ParseLaunchPath, FindsThePartitionOnTheSecondaryDrive)
{
    const LaunchLocation launch = Parse("\\Device\\Harddisk1\\Partition14\\default.xbe");
    EXPECT_EQ(launch.drive, HARD_DRIVE_SECONDARY);
    EXPECT_EQ(launch.partition, 13);
}

TEST(ParseLaunchPath, IgnoresCase)
{
    EXPECT_EQ(Parse("\\device\\harddisk0\\partition1\\default.xbe").partition, 0);
}

TEST(ParseLaunchPath, AcceptsAPathWithoutAFile)
{
    EXPECT_EQ(Parse("\\Device\\Harddisk0\\Partition2").partition, 1);
}

TEST(ParseLaunchPath, StopsAtTheGivenLength)
{
    const std::string path = "\\Device\\Harddisk0\\Partition12";
    EXPECT_EQ(ParseLaunchPath(path.c_str(), path.size() - 1).partition, 0);
}

TEST(ParseLaunchPath, AnythingElseIsUnknown)
{
    for (const char *path : {"",
                             "\\Device\\CdRom0\\default.xbe",
                             "\\Device\\Harddisk\\Partition1\\default.xbe",
                             "\\Device\\Harddisk2\\Partition1\\default.xbe",
                             "\\Device\\Harddisk0\\default.xbe",
                             "\\Device\\Harddisk0\\Partition\\default.xbe",
                             "\\Device\\Harddisk0\\Partition0\\default.xbe",
                             "\\Device\\Harddisk0\\Partition15\\default.xbe",
                             "\\Device\\Harddisk0\\Partition99999999999\\default.xbe",
                             "\\Device\\Harddisk0\\Partition6x\\default.xbe"})
    {
        EXPECT_EQ(Parse(path).partition, -1) << path;
    }
}

TEST(ParseLaunchPath, NoPathIsUnknown)
{
    EXPECT_EQ(ParseLaunchPath(NULL, 0).partition, -1);
}

TEST(DriveSelection, StartsOnThePrimaryDrive)
{
    EXPECT_EQ(LaunchedFrom(HARD_DRIVE_SECONDARY, F).Selected(), HARD_DRIVE_PRIMARY);
}

TEST(DriveSelection, SwitchesToTheOtherDriveAndBack)
{
    DriveSelection drives = LaunchedFrom(HARD_DRIVE_PRIMARY, F);
    drives.Select(drives.Other());
    EXPECT_TRUE(drives.IsSecondary());
    drives.Select(drives.Other());
    EXPECT_FALSE(drives.IsSecondary());
}

TEST(DriveSelection, LaunchPartitionOnlyCountsOnItsOwnDrive)
{
    DriveSelection drives = LaunchedFrom(HARD_DRIVE_PRIMARY, F);
    EXPECT_EQ(drives.LaunchPartition(), F);
    drives.Select(HARD_DRIVE_SECONDARY);
    EXPECT_EQ(drives.LaunchPartition(), -1);
}

TEST(DriveSelection, KnowsTheLaunchLocationFromTheOtherDriveToo)
{
    DriveSelection drives = LaunchedFrom(HARD_DRIVE_PRIMARY, F);
    drives.Select(HARD_DRIVE_SECONDARY);
    EXPECT_TRUE(drives.IsLaunchLocationKnown());
}

TEST(DriveSelection, ADvdIsNoKnownLocation)
{
    EXPECT_FALSE(LaunchedFrom(HARD_DRIVE_PRIMARY, -1).IsLaunchLocationKnown());
}
