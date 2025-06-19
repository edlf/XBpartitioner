// fatxgui's PC side of the browser: listing folders and drives

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "local_folder.hpp"
#include "test_platform.hpp"

using namespace fatxgui;

namespace
{

// A folder with "b.txt" (5 bytes), "A.txt" and a "zfolder" folder, removed afterwards
class LocalFolder : public testing::Test
{
  protected:
    LocalFolder()
    {
        m_folder = test_temp_path("fatxgui_local");
        std::filesystem::create_directories(m_folder / "zfolder");
        std::ofstream(m_folder / "b.txt") << "hello";
        std::ofstream(m_folder / "A.txt");
    }
    ~LocalFolder()
    {
        std::error_code error;
        std::filesystem::remove_all(m_folder, error);
    }

    std::filesystem::path m_folder;
};

// A listed name, to compare with a plain string
std::string Name(const LocalEntry &entry)
{
    return std::filesystem::path(entry.name).string();
}

} // namespace

TEST_F(LocalFolder, ListsFoldersFirstThenNamesIgnoringCase)
{
    std::vector<LocalEntry> entries;
    std::string error;
    ASSERT_TRUE(list_local_folder(m_folder, &entries, &error)) << error;
    ASSERT_EQ(entries.size(), 3u);
    EXPECT_EQ(Name(entries[0]), "zfolder");
    EXPECT_TRUE(entries[0].directory);
    EXPECT_EQ(Name(entries[1]), "A.txt");
    EXPECT_EQ(Name(entries[2]), "b.txt");
    EXPECT_EQ(entries[2].size, 5u);
}

TEST_F(LocalFolder, AnEmptyFolderHasNoEntries)
{
    std::vector<LocalEntry> entries;
    std::string error;
    ASSERT_TRUE(list_local_folder((m_folder / "zfolder"), &entries, &error));
    EXPECT_TRUE(entries.empty());
}

TEST_F(LocalFolder, AMissingFolderIsAnError)
{
    std::vector<LocalEntry> entries;
    std::string error;
    EXPECT_FALSE(list_local_folder((m_folder / "missing"), &entries, &error));
    EXPECT_FALSE(error.empty());
}

TEST(LocalDrives, IncludeTheSystemDrive)
{
#ifdef _WIN32
    wchar_t windows[MAX_PATH];
    GetWindowsDirectoryW(windows, MAX_PATH);
    const std::filesystem::path root = std::filesystem::path(windows).root_path();
#else
    const std::filesystem::path root = "/";
#endif
    bool found = false;
    for (const LocalDrive &drive : list_local_drives())
    {
        found = found || std::filesystem::path(drive.root) == root;
    }
    EXPECT_TRUE(found);
}

TEST(LocalTimeText, EmptyForAnUnsetTime)
{
    EXPECT_EQ(local_time_text(0), "");
}
