#ifndef PARTITION_H_
#define PARTITION_H_

#include <stddef.h>

// The XDK has no <stdint.h> (and mixing it with the XDK headers causes
// redefinitions), so Microsoft's compilers get the types by hand
#ifdef _MSC_VER
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;
typedef unsigned __int64 uint64_t;
typedef __int64 int64_t;
#else
#include <stdint.h>
#endif

// printf formats for uint64_t and int64_t: "%" U64_FORMAT
#ifdef _MSC_VER
#define U64_FORMAT "I64u"
#define I64_FORMAT "I64d"
#else
#include <inttypes.h>
#define U64_FORMAT PRIu64
#define I64_FORMAT PRId64
#endif

#define IOCTL_CMD_LBA48_ACCESS 0xcafebabe
#define IOCTL_SUBCMD_GET_INFO 0

#define LBA48_GET_INFO_MAGIC1_IDX 0
#define LBA48_GET_INFO_MAGIC1_VAL 0xcafebabe
#define LBA48_GET_INFO_MAGIC2_IDX 1
#define LBA48_GET_INFO_MAGIC2_VAL 0xbabeface
#define LBA48_GET_INFO_PATCHCODE_VERSION_IDX 2
#define LBA48_GET_INFO_LOWCODE_BASE_IDX 3
#define LBA48_GET_INFO_HIGHCODE_BASE_IDX 4
#define LBA48_GET_INFO_PATCHSEG_SIZE_IDX 5
#define LBA48_GET_INFO_PART_TABLE_OFS_IDX 6

#define LBA48_Partition_Table_Magic "****PARTINFO****"
#define LBA48_Partition_Name_C "XBOX SHELL C"
#define LBA48_Partition_Name_E "XBOX DATA E"
#define LBA48_Partition_Name_X "XBOX CACHE X"
#define LBA48_Partition_Name_Y "XBOX CACHE Y"
#define LBA48_Partition_Name_Z "XBOX CACHE Z"
#define LBA48_Partition_Name_F "XBOX EXTRA F"
#define LBA48_Partition_Name_G "XBOX EXTRA G"

// The xbox currently only supports 512 byte hdd/ssds
const uint32_t HDD_SECTOR_SIZE = 512;

const uint32_t XBOX_SWAPPART1_LBA_START = 0x400;
const uint32_t XBOX_SWAPPART_LBA_SIZE = 0x177000;
const uint32_t XBOX_SWAPPART2_LBA_START = (XBOX_SWAPPART1_LBA_START + XBOX_SWAPPART_LBA_SIZE);
const uint32_t XBOX_SWAPPART3_LBA_START = (XBOX_SWAPPART2_LBA_START + XBOX_SWAPPART_LBA_SIZE);

const uint32_t XBOX_SYSPART_LBA_START = (XBOX_SWAPPART3_LBA_START + XBOX_SWAPPART_LBA_SIZE);
const uint32_t XBOX_SYSPART_LBA_SIZE = 0xfa000;

const uint32_t XBOX_DATAPART_LBA_START = (XBOX_SYSPART_LBA_START + XBOX_SYSPART_LBA_SIZE);
const uint32_t XBOX_DATAPART_LBA_SIZE = 0x9896b0;

// F Start default is 0x00EE8AB0
const uint32_t XBOX_PART6_LBA_START = (XBOX_DATAPART_LBA_START + XBOX_DATAPART_LBA_SIZE);
const uint32_t XBOX_STANDARD_MAX_LBA = (XBOX_DATAPART_LBA_START + XBOX_DATAPART_LBA_SIZE);

// Partitions 1-5 (E, C, X, Y, Z) are the stock ones, 6-14 are extended (F, G, ...)
const int XBOX_STANDARD_PARTITION_COUNT = 5;

const uint32_t PE_PARTFLAGS_EMPTY = 0x0;
const uint32_t PE_PARTFLAGS_IN_USE = 0x80000000;

#define LBA48_MAX_LBA 0xFFFFFFFFFFFF
// Align to 4k sector boundaries (4096/512=8)
#define LBA_ALIGNMENT 0x8
#define LBA_ALIGNMENT_MASK (LBA48_MAX_LBA - (LBA_ALIGNMENT - 1))

#define SECTORS_PER_CLUSTER 32

#define SCALE_MEGABYTE 0x100000
#define SCALE_GIGABYTE 0x40000000

#define LBA_LOWER_BITS 0xFFFFFFFF
// Largest partition: it gets 1 MB clusters, the biggest hard drives can have
#define LBA48_V4_MAX_CLUSTER_KB 1024
#define LBASIZE_16TB 0x800000000
// v3 kernels only mount FATX clusters up to 64 KB: partitions at most 1TB
#define LBA48_V3_MAX_CLUSTER_KB 64
#define LBASIZE_LBA48_V3_MAX 0x80000000

// The backup table is at the end of the disk: the last sector, or on 512e
// drives the first sector of the last 4K block (aligned, like Fatxplorer).
// Partitions end before it.
#define RESERVED_SPACE_END_LBA 0x1
#define MAX_HDD_SIZE_LBA48_V3 0xFFFFFFFF

const uint32_t XboxPartitionNameMaxLength = 0x10;

typedef struct
{
    unsigned char Name[XboxPartitionNameMaxLength];
    uint32_t Flags;
    uint32_t LBAStart;
    uint32_t LBASize;
    uint16_t LBAStart_high;
    uint16_t LBASize_high;
} XboxPartitionTableEntry;

const uint32_t XboxPartitionTableMagicSize = 0x10;
const uint32_t XboxPartitionTableHeaderVersionSize = 0x1;
const uint32_t XboxPartitionTableHeaderReservedSize = 0x1F;
const uint32_t XboxPartitionTableEntrySize = 0x20;
const uint32_t XboxPartitionTableEntryCount = 14;
const uint32_t XboxPartitionTableFooterSize = 0x10;

const uint32_t XboxPartitionTableSize = XboxPartitionTableMagicSize + XboxPartitionTableHeaderVersionSize + XboxPartitionTableHeaderReservedSize +
                                        (XboxPartitionTableEntryCount * XboxPartitionTableEntrySize) + XboxPartitionTableFooterSize;

static_assert(sizeof(XboxPartitionTableEntry) == XboxPartitionTableEntrySize, "XboxPartitionTableEntry size is wrong!");

// XboxPartitionTable::Version: how the LBAs are stored
const unsigned char XBOX_TABLE_VERSION_LBA48_V3 = 0x00; // 32 bit LBAs
const unsigned char XBOX_TABLE_VERSION_LBA48_V4 = 0x01; // 48 bit LBAs (the _high fields)
const unsigned char XBOX_TABLE_VERSION_SECONDARY = 0x02; // As v4, on Cerbios's secondary drive
const unsigned char XBOX_TABLE_VERSION_TITAN = 0x03;    // Titan patched BIOSes (only use the backup table)

typedef struct
{
    unsigned char Magic[XboxPartitionTableMagicSize];
    unsigned char Version;
    unsigned char Reserved[XboxPartitionTableHeaderReservedSize];
    XboxPartitionTableEntry TableEntries[XboxPartitionTableEntryCount];
    unsigned char Footer[XboxPartitionTableFooterSize];
} XboxPartitionTable;

// The table is read and written as exactly one 512 byte sector
static_assert(sizeof(XboxPartitionTable) == XboxPartitionTableSize, "XboxPartitionTable size is wrong!");
static_assert(XboxPartitionTableSize == HDD_SECTOR_SIZE, "XboxPartitionTable must fill one sector!");
// The version right after the magic, the entries where they always were
static_assert(offsetof(XboxPartitionTable, Version) == 0x10, "XboxPartitionTable::Version is misplaced!");
static_assert(offsetof(XboxPartitionTable, TableEntries) == 0x30, "XboxPartitionTable::TableEntries is misplaced!");

class PartitionTableEditor
{

  public:
    // physical_4k: 512e drive, see GetBackupTableLba()
    PartitionTableEditor(const uint64_t total_hdd_lba, const bool lbav4, const bool physical_4k);
    PartitionTableEditor(const XboxPartitionTable &part_table, const uint64_t total_hdd_lba, const bool lbav4, const bool physical_4k);

    // 0 if there is none (unknown size, or no room after the stock partitions)
    uint64_t GetBackupTableLba() const;
    // Capped for pre v4; where older builds put the backup
    uint64_t GetLastSectorLba() const;
    // Writing the backup would then overwrite that partition, so it's skipped
    // (tables made before the backup moved on 512e drives)
    bool OverlapsBackupTable() const;
    bool OverlapsSector(const uint64_t lba) const;
    // The partition covering the backup sector, if dropping its last 4K
    // block would uncover it; otherwise -1
    int FindBackupShrinkCandidate() const;

    void SetupPartitionsStock();
    void SetupPartitionsFOnly();
    void SetupPartitionsFGSplit();
    // Without the stock partitions, from the first usable sector on: only for a
    // drive the Xbox doesn't start from
    void SetupPartitionsWholeDiskF();
    void SetupPartitionsWholeDiskFG();

    XboxPartitionTable GetPartitionTable() const;

    void LoadNewTable(const XboxPartitionTable &part_table);

    // Up to XboxPartitionNameMaxLength characters, space padded
    void SetPartitionName(const uint16_t partition_number, const char *name);
    void SetPartitionStart(const int partition_number, const uint64_t value);
    void SetPartitionSize(const int partition_number, const uint64_t value);

    uint64_t GetPartitionSize(const int partition_number) const;
    uint64_t GetPartitionStart(const int partition_number) const;

    void ErasePartition(const int partition_number);

    void EnablePartition(const int partition_number);
    void DisablePartition(const int partition_number);
    bool IsPartitionEnabled(const int partition_number) const;

    unsigned int CalculateClusterSizeForPartition(const int partition_number) const;
    unsigned int CalculateClusterSize(const uint64_t lba_size) const;

    XboxPartitionTableEntry GetPartitionEntry(const int partition_number) const;
    // Names and the unused fields of disabled entries are ignored
    bool HasSameLayout(const PartitionTableEditor &other) const;
    // False if other partitions have moved into its range since
    bool RestorePartitionEntry(const int partition_number, const XboxPartitionTableEntry &entry);

    bool HasMagic() const;
    static bool HasMagic(const XboxPartitionTable &part_table);
    // lba48 v4 only
    static bool HasHighLbaBits(const XboxPartitionTable &part_table);
    // Has the magic and a version other than v3, v4, secondary drive or Titan
    static bool HasUnknownVersion(const XboxPartitionTable &part_table);
    // With the magic, but no partitions
    static XboxPartitionTable EmptyTable();
    // The version a primary drive's table written in this mode gets
    static unsigned char VersionFor(const bool lbav4);
    // Magic, at least one partition in use, each with a size, after the first
    // usable sector, inside the disk (if total_sectors is known), no overlaps
    static bool IsTableUsable(const XboxPartitionTable &part_table, const uint64_t total_sectors);
    // Overlapping or sharing a start (also when one is empty): must not be written
    bool FindConflict(int *first, int *second) const;
    // Starts in the reserved area before XBOX_SWAPPART1_LBA_START (damaged or
    // foreign kernel tables): must not be written or formatted
    bool FindPartitionBeforeUsableStart(int *partition) const;
    // Ends after the drive's last sector (a layout for a bigger drive). None if
    // the size is unknown.
    bool FindPartitionPastEnd(int *partition) const;
    // The same, leaving out those that are in the same place in `before`: a
    // table can be fixed one partition at a time
    bool FindNewPartitionPastEnd(const PartitionTableEditor &before, int *partition) const;
    void WriteMagic();

    // -1 when every slot is in use
    int GetFirstAvailablePartitionSlot() const;
    int GetActivePartitionCount() const;
    uint64_t GetUsableLBAs() const;

    // From the first usable sector on; 0 if the disk is full
    uint64_t GetFirstFreeStart() const;

    uint64_t GetAvailableLBAs() const;

    // Up to the next partition or the end of the disk
    uint64_t GetAvailableFreeSpaceForPartition(const int partition_number) const;

    // Back to the previous partition or the first usable sector
    uint64_t GetAvailableFreeSpaceForPartitionBefore(const int partition_number) const;

    // 16TB with v4 (1 MB clusters), 1TB with v3 (64 KB clusters)
    uint64_t GetMaxPartitionSize() const;
    // In KB
    unsigned int GetMaxClusterSize() const;
    // The free space after (or before) it, up to GetMaxPartitionSize()
    uint64_t GetGrowthLimit(const int partition_number) const;
    uint64_t GetGrowthLimitBefore(const int partition_number) const;

    void PartitionIncreaseSizeBy(const int partition_number, const uint64_t delta);
    void PartitionDecreaseSizeBy(const int partition_number, const uint64_t delta);

    // The end stays: forward shrinks (down to one 4K block), back grows. A zero
    // size partition moves instead.
    void PartitionStartForward(const int partition_number, const uint64_t delta);
    void PartitionStartBack(const int partition_number, const uint64_t delta);

    // Typed values: clamped and aligned like the steps above
    void MovePartitionStartTo(const int partition_number, const uint64_t start);
    void ResizePartitionTo(const int partition_number, const uint64_t size);

    uint64_t AlignStartTo4k(const uint64_t value) const;
    uint64_t AlignTo4k(const uint64_t value) const;
    bool IsAlignedTo4k(const uint64_t value) const;

  private:
    // 0 to XboxPartitionTableEntryCount - 1; negative numbers are refused too
    static bool IsIndex(const int partition_number);
    bool IsPastEnd(const int partition_number) const;
    void SortPartitions(uint64_t *starts, uint64_t *ends) const;
    // A valid table without partitions, for the presets to fill
    void ClearTable();
    // F, or F and G, in the space from start to the end of the disk
    void AddFFrom(const uint64_t start);
    void AddFAndGFrom(const uint64_t start);

    // For zero size partitions: the whole partition moves
    void PartitionMoveBack(const int partition_number, const uint64_t delta);
    void PartitionMoveForward(const int partition_number, const uint64_t delta);

    void SetupMaxSize();
    void DropHighLbaBitsIfNotV4();
    bool IsRangeFree(const uint64_t start, const uint64_t end) const;
    bool IsNameBlank(const int partition_number) const;
    void MarkEnabled(const int partition_number);

    XboxPartitionTable m_table;
    uint64_t m_hdd_lba_size;
    // Without the space before the first usable sector and the backup
    uint64_t m_usable_lba_size;
    // Last position where a partition can land
    uint64_t m_last_usable_lba;
    uint64_t m_backup_table_lba;
    uint64_t m_last_sector_lba;
    bool m_lba_v4;
    bool m_physical_4k;
};

// "FATX"
#define FATX_signature 1481916742

// Code stolen from PrometheOS
#define FAT_VOLUME_NAME_LENGTH 32
#define FAT_ONLINE_DATA_LENGTH 2048

typedef struct _FAT_VOLUME_METADATA
{
    uint32_t Signature;
    uint32_t SerialNumber;
    uint32_t SectorsPerCluster;
    uint32_t RootDirFirstCluster;
#ifdef _MSC_VER
    wchar_t VolumeName[FAT_VOLUME_NAME_LENGTH];
#else
    char16_t VolumeName[FAT_VOLUME_NAME_LENGTH]; // UTF-16, as on the Xbox
#endif
    unsigned char OnlineData[FAT_ONLINE_DATA_LENGTH];
    // Unused space in the block is filled with 0xFF bytes.
} FAT_VOLUME_METADATA, *PFAT_VOLUME_METADATA;

// On disk layout: the fix-up writes SectorsPerCluster in place
static_assert(offsetof(FAT_VOLUME_METADATA, Signature) == 0, "FAT_VOLUME_METADATA layout is wrong!");
static_assert(offsetof(FAT_VOLUME_METADATA, SectorsPerCluster) == 8, "FAT_VOLUME_METADATA layout is wrong!");
static_assert(offsetof(FAT_VOLUME_METADATA, VolumeName) == 16, "FAT_VOLUME_METADATA layout is wrong!");
static_assert(sizeof(FAT_VOLUME_METADATA) == 0x850, "FAT_VOLUME_METADATA layout is wrong!");
static_assert(sizeof(FAT_VOLUME_METADATA) <= HDD_SECTOR_SIZE * 8, "FAT_VOLUME_METADATA must fit the 4 KB read buffer!");

#define ROUND_TO_PAGES(Size) (((ULONG_PTR)(Size) + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1))
// Theft over

// The FATX layout the kernel derives from a partition's size: a 4 KB
// header, the FAT (2 byte entries below 0xFFF0 clusters, otherwise 4,
// rounded up to 4 KB), then clusters 1 to cluster_limit - 1
const uint32_t FATX_HEADER_BYTES = 0x1000;
typedef struct
{
    uint32_t bytes_per_entry;
    uint64_t bytes_per_fat;
    uint64_t data_offset;   // Where cluster 1 starts
    uint64_t cluster_limit; // Last cluster number + 1
} FatxLayout;

FatxLayout FatxLayoutFor(const uint64_t lba_size, const uint32_t cluster_bytes);

// The header gives the cluster size in sectors: 512 bytes on hard drives,
// 4 KB on memory units (and USB sticks the Xbox formatted as one).
const uint32_t FATX_MEMORY_UNIT_SECTOR_SIZE = 4096;
const uint32_t FATX_HDD_MIN_SECTORS_PER_CLUSTER = 32;

// What a volume is on, which decides the sector size above
enum FatxMedium
{
    // Hard drive volumes always have clusters of 16 KB or more, 32 sectors
    // or more, so a smaller count is taken as a memory unit's
    FATX_MEDIUM_UNKNOWN = 0,
    FATX_MEDIUM_HARD_DRIVE,
    FATX_MEDIUM_MEMORY_UNIT
};

bool FatxIsMemoryUnit(const uint32_t sectors_per_cluster, const FatxMedium medium);
// In bytes; 0 if the header's value isn't a cluster size on that medium
uint32_t FatxClusterBytes(const uint32_t sectors_per_cluster, const FatxMedium medium);
// The header's value; 0 if that kind of volume can't have the size (hard
// drives: 16 KB to 1 MB, memory units: 4 KB to 64 KB)
uint32_t FatxSectorsPerCluster(const uint32_t cluster_bytes, const bool memory_unit);
// The cluster containing a byte offset, or 0 if it's in the header, the FAT
// or the unused tail
uint64_t FatxClusterAt(const FatxLayout &layout, const uint32_t cluster_bytes, const uint64_t byte_offset);

// XBpartitioner's cluster size in KB for a partition size: 16 KB up to
// 256 GB, doubling each time the size doubles
unsigned int ClusterSizeKbFor(const uint64_t lba_size);

typedef struct
{
    uint64_t lowest;
    uint64_t highest;
} FatxLbaRange;

// The sizes either side of lba_size whose FAT has the same size and entry
// width, found in LBA_ALIGNMENT steps from lba_size
FatxLbaRange FatxSameLayoutRange(const uint64_t lba_size, const uint32_t cluster_bytes);

// The size range where the FAT keeps its size, so a resize only needs a
// table change (capped by ClusterSizeKbFor() when growing). Shrinking also
// needs the dropped clusters to be free, see FatxCheckResize().
void FatxInPlaceResizeRange(const uint64_t lba_size, const uint32_t cluster_bytes, uint64_t *min_lba, uint64_t *max_lba);

#endif // PARTITION_H_