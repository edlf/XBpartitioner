// The file browser's partition pane, after the volume under it was rebuilt

#include <gtest/gtest.h>
#include <stdio.h>
#include <filesystem>
#include <string>
#include <vector>
#include "fatx_pane.hpp"
#include "fatx_writer.hpp"
#include "test_platform.hpp"

using namespace fatxgui;

namespace
{

const uint64_t IMAGE = 8 * 1024 * 1024;

// An image file, its pane showing the folder "Games"
class FatxPaneTest : public testing::Test
{
  protected:
    FatxPaneTest() : m_path(test_temp_path("fatx_pane.img"))
    {
        WriteVolume({"Games", "Saves"});
        m_src.type = Source::IMAGE;
        m_src.path = m_path;
        m_src.bytes = IMAGE;
        m_src.medium = FATX_MEDIUM_HARD_DRIVE;
        Part part;
        part.sectors = IMAGE / HDD_SECTOR_SIZE;
        m_pane.Open(m_src, part);
        EXPECT_FALSE(m_pane.Rows().empty());
        if (!m_pane.Rows().empty())
        {
            m_pane.Open(0);
        }
    }
    ~FatxPaneTest() override
    {
        std::error_code error;
        std::filesystem::remove(m_path, error);
    }

    // Formats it, with these folders in the root, in this order on the disk
    void WriteVolume(const std::vector<std::string> &folders)
    {
        FILE *file = open_file(m_path, "w+b");
        ASSERT_NE(file, nullptr);
        ASSERT_TRUE(set_file_size(file, IMAGE));
        FileDevice device(file, 0);
        FatxWriter writer(device, IMAGE);
        ASSERT_TRUE(writer.Format());
        for (const std::string &name : folders)
        {
            uint32_t cluster;
            ASSERT_TRUE(writer.MakeDirectory(writer.RootCluster(), name.c_str(), &cluster));
            ASSERT_TRUE(writer.AddFile(cluster, ("in " + name).c_str(), "x", 1));
        }
        ASSERT_TRUE(writer.Flush());
        fclose(file);
    }

    const std::filesystem::path m_path;
    Source m_src;
    FatxPane m_pane;
};

} // namespace

TEST_F(FatxPaneTest, RefreshFollowsAFolderToItsNewCluster)
{
    const uint32_t before = m_pane.Here().cluster;
    WriteVolume({"Saves", "Games"}); // As defragmenting may order them
    m_pane.Refresh();

    EXPECT_NE(m_pane.Here().cluster, before);
    ASSERT_EQ(m_pane.Rows().size(), 1u);
    EXPECT_EQ(m_pane.Rows()[0].label, "in Games");
}

TEST_F(FatxPaneTest, RefreshGoesUpWhenTheFolderIsGone)
{
    WriteVolume({"Saves"});
    m_pane.Refresh();
    EXPECT_EQ(m_pane.Here().path, "");
}
