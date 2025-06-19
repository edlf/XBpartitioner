// The PC tools' file and drive names (platform.hpp, pc_image.hpp)

#include <gtest/gtest.h>
#include <filesystem>
#include <system_error>
#include "pc_image.hpp"
#include "platform.hpp"
#include "test_platform.hpp"

TEST(FolderItems, AMissingFolderIsAnError)
{
    std::error_code error;
    folder_items(test_temp_path("no_such_folder"), &error);
    EXPECT_TRUE(error);
}

#ifdef _WIN32

TEST(PathText, ANameThatIsNotValidUtf16StillShows)
{
    EXPECT_FALSE(path_text(std::wstring(L"half") + (wchar_t)0xD800).empty());
}

TEST(XboxName, OutsideAsciiIsNotAllowed)
{
    EXPECT_EQ(xbox_name(L"\x65E5\x672C"), "");
}

TEST(DrivePath, WithForwardSlashes)
{
    EXPECT_TRUE(is_drive_path("//./PhysicalDrive1"));
}

TEST(DrivePath, WithTheLongPathPrefix)
{
    EXPECT_TRUE(is_drive_path("\\\\?\\PhysicalDrive1"));
}

TEST(DrivePath, NotAFileWithTheLongPathPrefix)
{
    EXPECT_FALSE(is_drive_path("\\\\?\\C:\\disk.img"));
}

TEST(DrivePath, NotAFileOnAVolumeWithoutALetter)
{
    EXPECT_FALSE(is_drive_path("\\\\?\\Volume{12345678-0000-0000-0000-100000000000}\\images\\disk.img"));
}

TEST(DrivePath, AVolumeWithoutAFile)
{
    EXPECT_TRUE(is_drive_path("\\\\?\\Volume{12345678-0000-0000-0000-100000000000}"));
}

TEST(DrivePath, NotAFileOnANetworkShareInLowerCase)
{
    EXPECT_FALSE(is_drive_path("\\\\?\\unc\\server\\share\\disk.img"));
}

TEST(DrivePath, ADeviceByItsKernelName)
{
    EXPECT_TRUE(is_drive_path("\\\\?\\GLOBALROOT\\Device\\Harddisk1\\DR1"));
}

TEST(DrivePath, NotAnOrdinaryFile)
{
    EXPECT_FALSE(is_drive_path("C:\\disk.img"));
}

#endif
