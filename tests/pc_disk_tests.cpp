// The PC's writes to whole disks: the table writer (sector 0 and the backup)
// and PhysicalDisk, which fatxgui uses to repair and resize Xbox drives. A
// file stands in for the drive; it's opened the same way (unbuffered, write
// through), so the 4 KB block handling is what a drive gets.

#include <gtest/gtest.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "fatx_check.hpp"
#include "fatx_resize.hpp"
#include "fatx_trim.hpp"
#include "fatx_writer.hpp"
#include "pc_image.hpp"
#include "test_images.hpp"
#include "test_platform.hpp"
#include "platform.hpp"

namespace
{

// A table with partition 6 (F) at start for sectors
XboxPartitionTable MakeTable(uint64_t start, uint64_t sectors)
{
    XboxPartitionTable table;
    memset(&table, 0, sizeof(table));
    memcpy(table.Magic, LBA48_Partition_Table_Magic, sizeof(table.Magic));
    table.Version = XBOX_TABLE_VERSION_LBA48_V4;
    XboxPartitionTableEntry &entry = table.TableEntries[5];
    memcpy(entry.Name, "XBOX F          ", sizeof(entry.Name));
    entry.Flags = PE_PARTFLAGS_IN_USE;
    entry.LBAStart = (uint32_t)start;
    entry.LBASize = (uint32_t)sectors;
    return table;
}

uint64_t EntrySize(const XboxPartitionTable &table)
{
    return table.TableEntries[5].LBASize | (uint64_t)table.TableEntries[5].LBASize_high << 32;
}

// A temporary file, removed afterwards
class TempFile
{
  public:
    // drive: where a file standing in for a drive can be (see DrivePath())
    explicit TempFile(const char *name, bool drive = false)
    {
        m_path = (drive ? test_drive_file(name) : test_temp_path(name)).string() + ".img";
    }
    ~TempFile()
    {
        std::error_code error;
        std::filesystem::remove(m_path, error);
    }
    // What opens it as a drive
    std::string DrivePath() const
    {
        return as_drive_path(m_path);
    }
    const char *Path() const
    {
        return m_path.c_str();
    }

  private:
    std::string m_path;
};

} // namespace

TEST(DiskTable, WritesSectorZeroAndTheBackups)
{
    const uint64_t disk_bytes = 1024 * MB;
    const uint64_t sectors = disk_bytes / HDD_SECTOR_SIZE;
    SparseDevice disk;
    const XboxPartitionTable old_table = MakeTable(2048, 64 * MB / HDD_SECTOR_SIZE);
    ASSERT_TRUE(disk.Write(0, &old_table, sizeof(old_table)));

    // A Titan backup in the last sector, and something else in the last 4K block
    XboxPartitionTable titan = old_table;
    titan.Version = XBOX_TABLE_VERSION_TITAN;
    ASSERT_TRUE(disk.Write((sectors - 1) * HDD_SECTOR_SIZE, &titan, sizeof(titan)));
    XboxPartitionTable other = MakeTable(4096, 8);
    ASSERT_TRUE(disk.Write((sectors - LBA_ALIGNMENT) * HDD_SECTOR_SIZE, &other, sizeof(other)));

    DiskTable table(disk, disk_bytes, 5);
    const uint64_t new_size = (5ULL << 32) + 2048; // Needs the high bits
    ASSERT_TRUE(table.SetSize(new_size));

    XboxPartitionTable main, backup, untouched;
    ASSERT_TRUE(disk.Read(0, &main, sizeof(main)));
    ASSERT_TRUE(disk.Read((sectors - 1) * HDD_SECTOR_SIZE, &backup, sizeof(backup)));
    ASSERT_TRUE(disk.Read((sectors - LBA_ALIGNMENT) * HDD_SECTOR_SIZE, &untouched, sizeof(untouched)));
    EXPECT_EQ(EntrySize(main), new_size);
    EXPECT_EQ(EntrySize(backup), new_size);
    EXPECT_EQ(backup.Version, XBOX_TABLE_VERSION_TITAN); // Kept
    EXPECT_EQ(memcmp(&untouched, &other, sizeof(other)), 0);
}

// Writes fail from one offset on, like a bad sector at the end of the disk
class FailingTailDevice : public FatxDevice
{
  public:
    FailingTailDevice(FatxDevice &inner, uint64_t fail_from) : m_inner(inner), m_fail_from(fail_from)
    {
    }
    bool Read(uint64_t offset, void *buffer, uint32_t length) override
    {
        return m_inner.Read(offset, buffer, length);
    }
    bool Write(uint64_t offset, const void *buffer, uint32_t length) override
    {
        return offset < m_fail_from && m_inner.Write(offset, buffer, length);
    }

  private:
    FatxDevice &m_inner;
    uint64_t m_fail_from;
};

TEST(DiskTable, FailedBackupWriteLeavesSectorZeroAlone)
{
    const uint64_t disk_bytes = 1024 * MB;
    const uint64_t sectors = disk_bytes / HDD_SECTOR_SIZE;
    SparseDevice disk;
    const XboxPartitionTable old_table = MakeTable(2048, 64 * MB / HDD_SECTOR_SIZE);
    ASSERT_TRUE(disk.Write(0, &old_table, sizeof(old_table)));
    ASSERT_TRUE(disk.Write((sectors - 1) * HDD_SECTOR_SIZE, &old_table, sizeof(old_table)));

    FailingTailDevice failing(disk, (sectors - 1) * HDD_SECTOR_SIZE);
    DiskTable table(failing, disk_bytes, 5);
    EXPECT_FALSE(table.SetSize(4096));

    XboxPartitionTable main;
    ASSERT_TRUE(disk.Read(0, &main, sizeof(main)));
    EXPECT_EQ(EntrySize(main), EntrySize(old_table));
}

TEST(DiskTable, TinyImageNeverTakesSectorZeroForABackup)
{
    // 8 sectors: the last 4K block starts at sector 0
    SparseDevice disk;
    const XboxPartitionTable old_table = MakeTable(2, 4);
    ASSERT_TRUE(disk.Write(0, &old_table, sizeof(old_table)));
    const XboxPartitionTable new_table = MakeTable(2, 6);
    EXPECT_TRUE(update_backup_tables(disk, LBA_ALIGNMENT * HDD_SECTOR_SIZE, old_table, new_table));

    XboxPartitionTable main;
    ASSERT_TRUE(disk.Read(0, &main, sizeof(main)));
    EXPECT_EQ(EntrySize(main), 4u);
}

TEST(DiskTable, RefusesWithoutATable)
{
    SparseDevice disk;
    DiskTable table(disk, 64 * MB, 5);
    EXPECT_FALSE(table.SetSize(2048));
}

TEST(PhysicalDisk, WritesPartOfABlockAndKeepsTheRest)
{
    TempFile temp("fatx_windisk_part");
    std::vector<unsigned char> pattern(64 * 1024);
    for (size_t i = 0; i < pattern.size(); i++)
    {
        pattern[i] = (unsigned char)(i * 7 + 3);
    }
    FILE *file = NULL;
    ASSERT_NE(file = open_file(temp.Path(), "wb"), nullptr);
    fwrite(pattern.data(), 1, pattern.size(), file);
    fclose(file);

    {
        PhysicalDisk disk;
        unsigned long error = 0;
        ASSERT_TRUE(disk.Open(temp.Path(), true, &error)) << error;
        EXPECT_EQ(disk.Size(), pattern.size());

        // Starts and ends inside blocks, and crosses two of them
        std::vector<unsigned char> data(10000, 0xAB);
        ASSERT_TRUE(disk.Write(1000, data.data(), (uint32_t)data.size()));
        ASSERT_TRUE(disk.Sync());

        std::vector<unsigned char> back(10000);
        ASSERT_TRUE(disk.Read(1000, back.data(), (uint32_t)back.size()));
        EXPECT_EQ(back, data);
    }

    std::vector<unsigned char> after(pattern.size());
    ASSERT_NE(file = open_file(temp.Path(), "rb"), nullptr);
    ASSERT_EQ(fread(after.data(), 1, after.size(), file), after.size());
    fclose(file);
    for (size_t i = 0; i < after.size(); i++)
    {
        const unsigned char expected = (i >= 1000 && i < 11000) ? 0xAB : pattern[i];
        ASSERT_EQ(after[i], expected) << "at byte " << i;
    }
}

TEST(PhysicalDisk, RefusesToWriteWhenOpenedForReading)
{
    TempFile temp("fatx_windisk_ro");
    FILE *file = NULL;
    ASSERT_NE(file = open_file(temp.Path(), "wb"), nullptr);
    std::vector<unsigned char> zeros(8192, 0);
    fwrite(zeros.data(), 1, zeros.size(), file);
    fclose(file);

    PhysicalDisk disk;
    unsigned long error = 0;
    ASSERT_TRUE(disk.Open(temp.Path(), false, &error)) << error;
    const unsigned char byte = 1;
    EXPECT_FALSE(disk.Write(0, &byte, 1));
}

// What fatxgui does on a drive: a resize that moves clusters, through
// PhysicalDisk, with the size going into the disk's table and its backup
TEST(PhysicalDisk, ResizesAPartitionOnTheDisk)
{
    TempFile temp("fatx_windisk_resize");
    const uint64_t start = 2048;
    const uint64_t old_lba = 64 * MB / HDD_SECTOR_SIZE;
    const uint64_t disk_bytes = MB + 400 * MB;
    const uint64_t sectors = disk_bytes / HDD_SECTOR_SIZE;

    // The disk: a table, a backup in the last sector, and a filled partition
    {
        FILE *file = NULL;
        ASSERT_NE(file = open_file(temp.Path(), "w+b"), nullptr);
        ASSERT_TRUE(set_file_size(file, disk_bytes));
        FileDevice image(file, 0);
        const XboxPartitionTable table = MakeTable(start, old_lba);
        ASSERT_TRUE(image.Write(0, &table, sizeof(table)));
        ASSERT_TRUE(image.Write((sectors - 1) * HDD_SECTOR_SIZE, &table, sizeof(table)));
        FatxOffsetDevice partition(image, start * HDD_SECTOR_SIZE);
        FatxWriter writer(partition, old_lba * HDD_SECTOR_SIZE, CLUSTER);
        ASSERT_TRUE(writer.Format());
        std::vector<unsigned char> data(100 * 1024);
        for (int i = 0; i < 20; i++)
        {
            memset(data.data(), i + 1, data.size());
            ASSERT_TRUE(writer.AddFile(writer.RootCluster(), ("file" + std::to_string(i)).c_str(), data.data(), (uint32_t)data.size()));
        }
        ASSERT_TRUE(writer.Flush());
        fclose(file);
    }

    uint64_t new_lba = 0;
    {
        PhysicalDisk disk;
        unsigned long error = 0;
        ASSERT_TRUE(disk.Open(temp.Path(), true, &error)) << error;
        FatxOffsetDevice partition(disk, start * HDD_SECTOR_SIZE);
        DiskTable table(disk, disk.Size(), 5);
        FatxMoveResult *move = new FatxMoveResult;
        ASSERT_TRUE(FatxResizeWithMoves(partition, old_lba, 352 * MB / HDD_SECTOR_SIZE, table, true, move)) << move->status;
        EXPECT_EQ(move->status, FATX_MOVE_DONE);
        EXPECT_GT(move->clusters_moved, 0u);
        new_lba = move->new_lba_size;
        delete move;

        FatxCheckResult *check = new FatxCheckResult;
        FatxCheck(partition, new_lba * HDD_SECTOR_SIZE, check);
        EXPECT_EQ(check->status, FATX_CHECK_DONE);
        EXPECT_EQ(check->errors, 0u);
        EXPECT_EQ(check->files, 20u);
        delete check;
    }

    // Both tables have the new size
    FILE *file = NULL;
    ASSERT_NE(file = open_file(temp.Path(), "rb"), nullptr);
    FileDevice image(file, 0);
    XboxPartitionTable main, backup;
    ASSERT_TRUE(image.Read(0, &main, sizeof(main)));
    ASSERT_TRUE(image.Read((sectors - 1) * HDD_SECTOR_SIZE, &backup, sizeof(backup)));
    fclose(file);
    EXPECT_EQ(EntrySize(main), new_lba);
    EXPECT_EQ(EntrySize(backup), new_lba);
}

// What fatxtool and fatxgui open: a \\.\ or /dev/ path is a drive (a file reached that
// way stands in for one), anything else an image
TEST(DiskTarget, OpensADevicePathAsADrive)
{
    TempFile temp("fatx_target_drive", true);
    {
        FILE *file = NULL;
        ASSERT_NE(file = open_file(temp.Path(), "w+b"), nullptr);
        ASSERT_TRUE(set_file_size(file, (64 * MB)));
        const XboxPartitionTable table = MakeTable(2048, 16 * MB / HDD_SECTOR_SIZE);
        fwrite(&table, 1, sizeof(table), file);
        fclose(file);
    }

    DiskTarget target;
    std::string error;
    ASSERT_TRUE(target.Open(temp.DrivePath(), true, false, &error)) << error;
    EXPECT_TRUE(target.IsDrive());
    EXPECT_EQ(target.File(), nullptr);
    EXPECT_EQ(target.Size(), 64 * MB);
    XboxPartitionTable table;
    ASSERT_TRUE(target.ReadTable(&table));

    // A drive has no "partition image" length to change
    EXPECT_EQ(target.Table(-1), nullptr);
    std::unique_ptr<FatxResizeTable> writer = target.Table(5);
    ASSERT_NE(writer, nullptr);
    ASSERT_TRUE(writer->SetSize(32 * MB / HDD_SECTOR_SIZE));
    ASSERT_TRUE(target.ReadTable(&table));
    EXPECT_EQ(EntrySize(table), 32 * MB / HDD_SECTOR_SIZE);
}

TEST(DiskTarget, OpensAnImage)
{
    TempFile temp("fatx_target_image");
    FILE *file = NULL;
    ASSERT_NE(file = open_file(temp.Path(), "wb"), nullptr);
    std::vector<unsigned char> zeros(1 * MB, 0);
    fwrite(zeros.data(), 1, zeros.size(), file);
    fclose(file);

    DiskTarget target;
    std::string error;
    ASSERT_TRUE(target.Open(temp.Path(), false, false, &error)) << error;
    EXPECT_FALSE(target.IsDrive());
    EXPECT_NE(target.File(), nullptr);
    XboxPartitionTable table;
    EXPECT_FALSE(target.ReadTable(&table)); // No table: a partition image
    EXPECT_NE(target.Table(-1), nullptr);   // Its size is the file's length
}

TEST(DiskTarget, ExplainsWhatCantBeOpened)
{
    DiskTarget drive;
    std::string error;
#ifdef _WIN32
    const std::string missing = "\\\\.\\PhysicalDrive97";
#else
    const std::string missing = "/dev/no_such_drive97";
#endif
    EXPECT_FALSE(drive.Open(missing, false, false, &error));
    EXPECT_NE(error.find(missing), std::string::npos) << error;

    DiskTarget image;
    EXPECT_FALSE(image.Open(std::filesystem::path("no") / "such" / "image.img", false, false, &error));
    EXPECT_NE(error.find("Can't open"), std::string::npos) << error;
}

// Growing on a disk with a backup table stops before the last 4K block,
// wherever XBpartitioner put the backup (last sector or that block)
TEST(DiskTarget, GrowingKeepsClearOfTheBackup)
{
    const uint64_t total = 20ULL * 1024 * 1024 * 1024 / HDD_SECTOR_SIZE + 5; // Not a whole number of 4K blocks
    XboxPartitionTable table = MakeTable(XBOX_PART6_LBA_START, 8 * MB / HDD_SECTOR_SIZE);
    const PartitionTableEditor editor(table, total, true, true);
    const uint64_t end = XBOX_PART6_LBA_START + 8 * MB / HDD_SECTOR_SIZE + editor.GetGrowthLimit(5);
    const uint64_t last_full_block = (total & ~(uint64_t)(LBA_ALIGNMENT - 1)) - LBA_ALIGNMENT;
    EXPECT_LE(end, last_full_block);
    EXPECT_LT(end, total - 1);
}
