// See fatx_import.hpp

#include "fatx_import.hpp"

#include <algorithm>
#include <ctype.h>
#include <map>
#include <memory>
#include <set>
#include <stdio.h>
#include <string.h>

#include "fatx_edit.hpp"
#include "fatx_folder.hpp"
#include "pc_image.hpp" // xbox_name
#include "platform.hpp"

namespace fs = std::filesystem;

namespace
{

const unsigned int FATX_FIRST_YEAR = 2000;
const unsigned int FATX_LAST_YEAR = FATX_FIRST_YEAR + 127; // 7 bits

std::string lower(const std::string &text)
{
    std::string result = text;
    for (char &c : result)
    {
        c = (char)tolower((unsigned char)c);
    }
    return result;
}

// For messages; names that don't convert still show something
std::string shown(const fs::path &path)
{
    return path_text(path);
}

FatxDirent dirent_for(const FatxImportItem &item)
{
    return fatx_dirent(item.name, item.directory, item.size, item.date, item.time);
}

// Names and entry counts per folder while planning: -1 is the target,
// others are indexes of planned folders
struct FolderUse
{
    std::set<std::string> names; // Lower case: the Xbox ignores case
    uint32_t entries = 0;
};

} // namespace

// What a plan keeps track of while it's made
struct FatxImporter::PlanState
{
    FatxImportPlan plan;
    std::map<int, FolderUse> folders;
};

// How far a running copy is, and who follows it
struct FatxImporter::CopyProgress
{
    FatxImportLog &log;
    FatxProgress *progress;
    const uint64_t total;
    uint64_t done;
    bool source_failed; // The PC file, not the volume, stopped the item being added

    void Add(uint32_t length)
    {
        done += length;
        log.Copied(done);
        if (progress != NULL && total > 0)
        {
            progress->Update((int)(done * 100 / total));
        }
    }
};

namespace
{

// A PC file read in order, moving the progress by its bytes. Refuses to read
// on once the copy is cancelled.
template <typename Progress> class ProgressSource : public FatxSource
{
  public:
    ProgressSource(FILE *file, Progress &copy) : m_file(file), m_copy(copy)
    {
    }
    bool Read(void *buffer, uint32_t length) override
    {
        if (m_copy.log.Cancelled())
        {
            return false;
        }
        if (fread(buffer, 1, length, m_file) != length)
        {
            m_copy.source_failed = true;
            return false;
        }
        m_copy.Add(length);
        return true;
    }

  private:
    FILE *m_file;
    Progress &m_copy;
};

} // namespace

void fatx_time_from_file_time(uint64_t file_time, uint16_t *date, uint16_t *time)
{
    LocalTime parts;
    if (!to_local_time(file_time, &parts) || parts.year < FATX_FIRST_YEAR)
    {
        *date = (1 << 5) | 1; // 2000-01-01 00:00
        *time = 0;
        return;
    }
    const unsigned int year = std::min<unsigned int>(parts.year, FATX_LAST_YEAR);
    *date = (uint16_t)(((year - FATX_FIRST_YEAR) << 9) | (parts.month << 5) | parts.day);
    *time = (uint16_t)((parts.hour << 11) | (parts.minute << 5) | (parts.second / 2));
}

FatxImporter::FatxImporter(FatxDevice &partition, uint64_t partition_bytes)
    : m_device(partition), m_partition_bytes(partition_bytes), m_writer(partition, partition_bytes)
{
}

std::string FatxImporter::Open(FatxProgress *progress, uint64_t clean_fingerprint)
{
    return fatx_open_for_changes(m_device, m_partition_bytes, m_writer, progress, clean_fingerprint);
}

uint64_t FatxImporter::ClustersFor(uint64_t bytes) const
{
    return (bytes + m_writer.ClusterBytes() - 1) / m_writer.ClusterBytes();
}

FatxImportPlan FatxImporter::Plan(const FatxImportTarget &target, const std::vector<fs::path> &sources)
{
    PlanState state;
    // The names already there can't be used again
    FatxFolderReader reader(m_device, m_partition_bytes);
    std::vector<FatxFolderEntry> existing;
    if (reader.Open() != FATX_FOLDER_OK || !reader.LeadsTo(target.path, target.cluster) || reader.List(target.cluster, &existing) != FATX_FOLDER_OK)
    {
        state.plan.skipped.push_back("The folder it goes in isn't there anymore, or can't be read: " + (target.path.empty() ? "\\" : target.path));
        return state.plan;
    }
    FolderUse &into = state.folders[-1];
    for (const FatxFolderEntry &entry : existing)
    {
        into.names.insert(lower(entry.name));
    }
    into.entries = (uint32_t)existing.size();
    const uint32_t entries_before = into.entries;

    for (const fs::path &source : sources)
    {
        Visit(source, Placement{-1, target.path}, &state);
    }

    // The target folder may need more clusters for its new entries
    const uint32_t per_cluster = m_writer.ClusterBytes() / sizeof(FatxDirent);
    const uint32_t entries_added = state.folders[-1].entries - entries_before;
    const uint32_t added = entries_added - std::min(entries_added, m_writer.FreeEntries(target.cluster));
    state.plan.clusters_needed += (added + per_cluster - 1) / per_cluster;
    state.plan.clusters_free = m_writer.FreeClusters();
    return state.plan;
}

bool FatxImporter::IsLeftOut(const fs::path &source) const
{
    // The names first: comparing the files themselves opens both
    std::error_code error;
    return !m_left_out.empty() && lower(path_text(source.filename())) == lower(path_text(m_left_out.filename())) &&
           fs::equivalent(source, m_left_out, error);
}

void FatxImporter::Visit(const fs::path &source, const Placement &place, PlanState *state)
{
    FatxImportPlan &plan = state->plan;
    if (IsLeftOut(source))
    {
        plan.skipped.push_back("The image itself: " + shown(source));
        return;
    }
    const std::string name = xbox_name(source);
    if (name.empty())
    {
        plan.skipped.push_back("Name too long (over 42) or not allowed on the Xbox: " + shown(source));
        return;
    }
    const std::string path = place.parent_path + "\\" + name;
    if (path.size() > FATX_MAX_PATH_LENGTH)
    {
        plan.skipped.push_back("Path over 240 characters on the Xbox: " + shown(source));
        return;
    }
    FolderUse &parent = state->folders[place.parent];
    if (parent.names.count(lower(name)) > 0)
    {
        plan.skipped.push_back("Already there (nothing is replaced): " + shown(source));
        return;
    }
    if (parent.entries >= FATX_MAX_FOLDER_ENTRIES)
    {
        plan.skipped.push_back("The folder it goes in would have over 4096 entries: " + shown(source));
        return;
    }

    std::error_code error;
    const bool directory = fs::is_directory(source, error);
    if (error)
    {
        plan.skipped.push_back("Can't read: " + shown(source));
        return;
    }
    if (directory)
    {
        parent.names.insert(lower(name));
        parent.entries++;
        AddFolder(source, name, place, state);
        return;
    }

    const uint64_t size = fs::file_size(source, error);
    if (error || size > FATX_MAX_FILE_SIZE)
    {
        plan.skipped.push_back(error ? "Can't read: " + shown(source) : "4 GB or bigger, too big for FATX: " + shown(source));
        return;
    }
    parent.names.insert(lower(name));
    parent.entries++;

    FatxImportItem item = {source, name, false, (uint32_t)size, 0, 0, place.parent};
    fatx_time_from_file_time(modified_time(source), &item.date, &item.time);
    plan.items.push_back(item);
    plan.bytes += size;
    plan.clusters_needed += ClustersFor(size);
}

void FatxImporter::AddFolder(const fs::path &source, const std::string &name, const Placement &place, PlanState *state)
{
    FatxImportPlan &plan = state->plan;
    const int index = (int)plan.items.size();
    FatxImportItem item = {source, name, true, 0, 0, 0, place.parent};
    fatx_time_from_file_time(modified_time(source), &item.date, &item.time);
    plan.items.push_back(item);

    std::error_code error;
    const Placement inside = {index, place.parent_path + "\\" + name};
    for (const fs::path &child : folder_items(source, &error))
    {
        Visit(child, inside, state);
    }
    if (error)
    {
        plan.skipped.push_back("Couldn't read all of: " + shown(source));
    }

    // Its entries, in whole clusters; at least one even when empty
    const uint32_t per_cluster = m_writer.ClusterBytes() / sizeof(FatxDirent);
    const uint32_t entries = state->folders[index].entries;
    plan.clusters_needed += std::max<uint64_t>(1, (entries + per_cluster - 1) / per_cluster);
}

FatxImportResult FatxImporter::Run(const FatxImportTarget &target, const FatxImportPlan &plan, FatxImportLog &log, FatxProgress *progress)
{
    FatxImportResult result;
    if (!plan.Fits())
    {
        result.failed = (int)plan.items.size();
        log.Note("Not enough free space: nothing was added.");
        return result;
    }
    CopyProgress copy = {log, progress, plan.bytes, 0, false};
    // Each planned folder's first cluster, once made (0: not made)
    std::vector<uint32_t> clusters(plan.items.size(), 0);
    for (size_t i = 0; i < plan.items.size(); i++)
    {
        if (log.Cancelled())
        {
            result.cancelled = true;
            break;
        }
        const FatxImportItem &item = plan.items[i];
        const uint32_t parent = item.parent < 0 ? target.cluster : clusters[item.parent];
        if (parent == 0)
        {
            result.failed++; // Its folder couldn't be made, already noted
            continue;
        }
        log.Starting(item);
        copy.source_failed = false;
        if (!AddOne(item, parent, &clusters[i], copy))
        {
            if (log.Cancelled())
            {
                result.cancelled = true;
                break;
            }
            result.failed++;
            result.unreadable += copy.source_failed ? 1 : 0;
            log.Note((copy.source_failed ? "Couldn't read: " : "Couldn't add: ") + shown(item.source));
            continue;
        }
        result.folders += item.directory ? 1 : 0;
        result.files += item.directory ? 0 : 1;
        result.bytes += item.size;
    }
    if (!m_writer.Flush())
    {
        result.failed++;
        log.Note("The last FAT changes could not be written: check the volume.");
    }
    return result;
}

bool FatxImporter::AddOne(const FatxImportItem &item, uint32_t parent_cluster, uint32_t *cluster, CopyProgress &copy)
{
    const FatxDirent like = dirent_for(item);
    if (item.directory)
    {
        return m_writer.MakeDirectory(parent_cluster, like, cluster);
    }
    FILE *file = open_file(item.source, "rb");
    if (file == NULL)
    {
        copy.source_failed = true;
        return false;
    }
    ProgressSource<CopyProgress> source(file, copy);
    const bool added = m_writer.AddFile(parent_cluster, like, source);
    fclose(file);
    return added;
}
