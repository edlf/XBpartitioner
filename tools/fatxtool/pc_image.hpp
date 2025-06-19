#ifndef PC_IMAGE_H_
#define PC_IMAGE_H_

// PC side pieces shared by fatxtool and fatxgui: image files, their tables,
// the cluster size change's plan file and filling an image from a folder.

#include "fatx_check.hpp"
#include "fatx_recluster.hpp"
#include "fatx_resize.hpp"
#include "fatx_trim.hpp"
#include "fatx_writer.hpp"
#include "platform.hpp" // file_size, make_sparse

#include <filesystem>
#include <memory>
#include <stdio.h>
#include <string>
#include <system_error>
#include <vector>

// E, C, X, Y, Z, then F, G, ...
char partition_letter(int index);

// A file, starting at base (a partition inside a disk image)
class FileDevice : public FatxDevice
{
  public:
    FileDevice(FILE *file, uint64_t base) : m_file(file), m_base(base)
    {
    }
    bool Read(uint64_t offset, void *buffer, uint32_t length) override;
    bool Write(uint64_t offset, const void *buffer, uint32_t length) override;
    // Flushes past the system's cache
    bool Sync() override;

  private:
    FILE *m_file;
    uint64_t m_base;
};

// A partition inside a disk (an image or a drive), for reading and writing
class FatxOffsetDevice : public FatxDevice
{
  public:
    FatxOffsetDevice(FatxDevice &inner, uint64_t base) : m_inner(inner), m_base(base)
    {
    }
    bool Read(uint64_t offset, void *buffer, uint32_t length) override
    {
        return m_inner.Read(m_base + offset, buffer, length);
    }
    bool Write(uint64_t offset, const void *buffer, uint32_t length) override
    {
        return m_inner.Write(m_base + offset, buffer, length);
    }
    bool Sync() override
    {
        return m_inner.Sync();
    }
    FatxMedium Medium() const override
    {
        return m_inner.Medium();
    }

  private:
    FatxDevice &m_inner;
    uint64_t m_base;
};

// A disk or image, saying what medium it is (see FatxClusterBytes())
class FatxMediumDevice : public FatxDevice
{
  public:
    FatxMediumDevice(FatxDevice &inner, FatxMedium medium) : m_inner(inner), m_medium(medium)
    {
    }
    bool Read(uint64_t offset, void *buffer, uint32_t length) override
    {
        return m_inner.Read(offset, buffer, length);
    }
    bool Write(uint64_t offset, const void *buffer, uint32_t length) override
    {
        return m_inner.Write(offset, buffer, length);
    }
    bool Sync() override
    {
        return m_inner.Sync();
    }
    FatxMedium Medium() const override
    {
        return m_medium;
    }

  private:
    FatxDevice &m_inner;
    const FatxMedium m_medium;
};

// Updates backup copies of the table, found in the last sector or the
// last 4K block (only copies that match the old table). False if one of
// them couldn't be written.
bool update_backup_tables(FatxDevice &disk, uint64_t disk_bytes, const XboxPartitionTable &old_table, const XboxPartitionTable &new_table);

// Stores a new partition size in a disk's table: sector 0, then the backup
class DiskTable : public FatxResizeTable
{
  public:
    DiskTable(FatxDevice &disk, uint64_t disk_bytes, int index) : m_disk(disk), m_disk_bytes(disk_bytes), m_index(index)
    {
    }
    bool SetSize(uint64_t new_lba_size) override;

  private:
    FatxDevice &m_disk;
    uint64_t m_disk_bytes;
    int m_index;
};

// Stores a new partition size: the file length for a partition image, or
// the table entry (and backup) for a disk image
class ImageTable : public FatxResizeTable
{
  public:
    // index -1 means a partition image
    ImageTable(FILE *file, int index) : m_file(file), m_index(index)
    {
    }
    bool SetSize(uint64_t new_lba_size) override;

  private:
    FILE *m_file;
    int m_index;
};

// ---- recluster: <image>.recluster lists what to copy from <image>.recluster.tmp

#pragma pack(push, 1)
typedef struct
{
    char magic[8];
    uint64_t partition_offset; // Bytes into the image
    uint64_t lba_size;
    uint32_t new_cluster_bytes;
    uint32_t range_count;
} ReclusterPlanHeader;
#pragma pack(pop)

extern const char RECLUSTER_MAGIC[8];

std::filesystem::path recluster_plan_path(const std::filesystem::path &image);
std::filesystem::path recluster_build_path(const std::filesystem::path &image);

// Written to a .part file first, then renamed
bool save_recluster_plan(const std::filesystem::path &path, const ReclusterPlanHeader &header, const std::vector<FatxRange> &ranges);
bool load_recluster_plan(const std::filesystem::path &path, ReclusterPlanHeader *header, std::vector<FatxRange> *ranges);
// Whether the copy onto the partition started and didn't end. If not, the
// partition is whole (it never started, it ended, or the image was replaced)
// and the plan is a leftover: copying again would undo later changes.
bool is_recluster_unfinished(FatxReader &image, const ReclusterPlanHeader &plan);
// False if one is still there; the build stays as long as its plan does
bool remove_recluster_files(const std::filesystem::path &plan_path, const std::filesystem::path &build_path);

// ---- make

// The file name if the Xbox accepts it, otherwise empty
std::string xbox_name(const std::filesystem::path &path);

// What's in a PC folder. *error: it couldn't be read, or not all of it.
std::vector<std::filesystem::path> folder_items(const std::filesystem::path &folder, std::error_code *error);

// ---- What a command works on

// A disk or partition image, or an Xbox drive (\\.\PhysicalDriveN or
// /dev/sdX, needs administrator or root rights). Drives are written straight
// to, unbuffered.
class DiskTarget
{
  public:
    ~DiskTarget();

    static bool IsDrivePath(const std::filesystem::path &path);
    // Also true for files in Linux's /dev/shm, though Open() takes those for drives
    static bool IsImagePath(const std::filesystem::path &path);

    // write: for repairs and resizes; on a drive with an Xbox partition table
    // it first checks the system allows writing (sector 0 is written back as
    // it is). ata: for TRIM.
    bool Open(const std::filesystem::path &path, bool write, bool ata, std::string *error);

    bool IsDrive() const
    {
        return m_drive != nullptr;
    }
    // The whole image or drive
    FatxDevice &Device()
    {
        return m_drive ? (FatxDevice &)*m_drive : (FatxDevice &)*m_image;
    }
    PhysicalDisk *Drive()
    {
        return m_drive.get();
    }
    // Images only (NULL for a drive)
    FILE *File()
    {
        return m_file;
    }
    uint64_t Size() const
    {
        return m_size;
    }
    // The table at sector 0, or false if there is none
    bool ReadTable(XboxPartitionTable *table);
    // Where a partition's new size goes: the table (and its backup), or for
    // index -1 a partition image's length (NULL on a drive)
    std::unique_ptr<FatxResizeTable> Table(int index);

  private:
    FILE *m_file = nullptr;
    std::unique_ptr<FileDevice> m_image;
    std::unique_ptr<PhysicalDisk> m_drive;
    uint64_t m_size = 0;
};

// ---- trim

// Decodes an IDENTIFY string (byte swapped)
std::string identify_string(const uint16_t *words, int count);

#endif // PC_IMAGE_H_
