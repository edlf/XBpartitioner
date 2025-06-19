// fatxgui's stock layout: the stock partitions on an image without a table

#define NOMINMAX
#include <gtest/gtest.h>
#include "stock_layout.hpp"
#include "test_images.hpp"

#include "browser_pane.hpp"
#include "file_preview.hpp"
#include "text.hpp"

using namespace fatxgui;

TEST(TransferText, GivesNoSpeedInTheFirstSecond)
{
    EXPECT_EQ(transfer_text(1024, 2048, 0.5), "1.00 KB of 2.00 KB");
}

TEST(TransferText, GivesTheSpeedAndTheTimeLeft)
{
    const uint64_t mb = 1024 * 1024;
    EXPECT_EQ(transfer_text(10 * mb, 100 * mb, 2.0), "10.00 MB of 100.00 MB, 5.00 MB/s, about 18 s left");
}

TEST(FilePreview, ShowsTextWithWindowsLineEnds)
{
    EXPECT_EQ(preview_text({'a', '\n', 'b', '\r', '\n'}), "a\r\nb\r\n");
}

TEST(FilePreview, DumpsOtherBytesAsHex)
{
    const std::string dump = preview_text({'X', 0, 0xFF});
    EXPECT_EQ(dump.substr(0, 19), "00000000  58 00 FF ");
    EXPECT_NE(dump.find(" X..\r\n"), std::string::npos);
}

TEST(PaneCounts, CountsWhatIsSelected)
{
    std::vector<PaneRow> rows = {{"Games", PANE_ROW_FOLDER, "", ""}, {"a.bin", PANE_ROW_FILE, "", ""}};
    rows[1].bytes = 1024;
    EXPECT_EQ(pane_counts(rows, {false, false}), "1 folder, 1 file, 1.00 KB");
    EXPECT_EQ(pane_counts(rows, {false, true}), "1 selected, 1.00 KB");
}

TEST(TransferText, CountsLongTimesInMinutesAndHours)
{
    EXPECT_EQ(duration_text(200), "3 min 20 s");
    EXPECT_EQ(duration_text(7500), "2 h 5 min");
}

namespace
{

const int STOCK_C = 1;
const int STOCK_X = 2;

void WriteFatxSignature(FatxDevice &disk, uint64_t lba)
{
    unsigned char sector[HDD_SECTOR_SIZE] = {};
    const uint32_t signature = FATX_signature;
    memcpy(sector, &signature, sizeof(signature));
    ASSERT_TRUE(disk.Write(lba * HDD_SECTOR_SIZE, sector, sizeof(sector)));
}

std::vector<Part> StockParts(FatxDevice &disk)
{
    std::vector<Part> parts;
    read_stock_parts(disk, &parts);
    return parts;
}

} // namespace

TEST(StockLayout, FoundWhenAStockPartitionHoldsFatx)
{
    SparseDevice disk;
    WriteFatxSignature(disk, XBOX_SYSPART_LBA_START);
    std::vector<Part> parts;
    EXPECT_TRUE(read_stock_parts(disk, &parts));
}

TEST(StockLayout, NotFoundOnABlankDisk)
{
    SparseDevice disk;
    std::vector<Part> parts;
    EXPECT_FALSE(read_stock_parts(disk, &parts));
}

TEST(StockLayout, NotFoundForFatxOnlyAtSectorZero)
{
    SparseDevice disk;
    WriteFatxSignature(disk, 0);
    std::vector<Part> parts;
    EXPECT_FALSE(read_stock_parts(disk, &parts));
}

TEST(StockLayout, ListsTheFiveStockPartitions)
{
    SparseDevice disk;
    WriteFatxSignature(disk, XBOX_SWAPPART1_LBA_START);
    EXPECT_EQ(StockParts(disk).size(), (size_t)XBOX_STANDARD_PARTITION_COUNT);
}

TEST(StockLayout, PlacesCAtTheStockOffset)
{
    SparseDevice disk;
    WriteFatxSignature(disk, XBOX_SYSPART_LBA_START);
    const Part c = StockParts(disk)[STOCK_C];
    EXPECT_EQ(c.start, XBOX_SYSPART_LBA_START);
    EXPECT_EQ(c.sectors, XBOX_SYSPART_LBA_SIZE);
}

TEST(StockLayout, PartitionsCannotGrow)
{
    SparseDevice disk;
    WriteFatxSignature(disk, XBOX_SWAPPART1_LBA_START);
    const Part x = StockParts(disk)[STOCK_X];
    EXPECT_EQ(x.max_sectors, x.sectors);
}
