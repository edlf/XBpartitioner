// See fatx_pane.hpp

#define NOMINMAX
#include "fatx_pane.hpp"

#include <algorithm>
#include <unordered_set>

#include "text.hpp"

namespace fatxgui
{

namespace
{

std::string folder_error(FatxFolderStatus status)
{
    switch (status)
    {
    case FATX_FOLDER_NOT_FATX:
        return "It isn't FATX (anymore).";
    case FATX_FOLDER_RESIZING:
        return "A resize was interrupted: finish it first.";
    case FATX_FOLDER_BAD_HEADER:
        return "The FATX header is damaged: Check shows more.";
    case FATX_FOLDER_BROKEN_CHAIN:
        return "This folder's clusters are damaged, it may be incomplete: Check shows more.";
    default:
        return "It could not be read.";
    }
}

bool lower_char_less(char a, char b)
{
    return tolower((unsigned char)a) < tolower((unsigned char)b);
}

bool lower_less(const std::string &a, const std::string &b)
{
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), lower_char_less);
}

// Folders first, then by name, ignoring case like the Xbox
bool listed_before(const FatxFolderEntry &a, const FatxFolderEntry &b)
{
    if (a.directory != b.directory)
    {
        return a.directory;
    }
    return lower_less(a.name, b.name);
}

// A folder's first cluster, 0 if it isn't there. Of several with the name (a
// damaged volume), the one that was at the cluster before.
uint32_t find_folder(const std::vector<FatxFolderEntry> &entries, const std::string &name, uint32_t cluster_before)
{
    uint32_t found = 0;
    for (const FatxFolderEntry &entry : entries)
    {
        if (entry.directory && entry.name == name && found != cluster_before)
        {
            found = entry.first_cluster;
        }
    }
    return found;
}

PaneRow row_for(const FatxFolderEntry &entry)
{
    PaneRow row;
    row.label = entry.name;
    row.kind = entry.directory ? PANE_ROW_FOLDER : PANE_ROW_FILE;
    row.size = entry.directory ? std::string() : size_text(entry.size);
    row.modified = fatx_time_text(entry.modified_date, entry.modified_time);
    row.bytes = entry.directory ? 0 : entry.size;
    row.modified_key = (uint64_t)entry.modified_date << 16 | entry.modified_time;
    return row;
}

// Fills a buffer up to its limit, then refuses the rest
class StartSink : public FatxFileSink
{
  public:
    StartSink(std::vector<unsigned char> &data, size_t limit) : m_data(data), m_limit(limit)
    {
    }
    bool Write(const void *data, uint32_t length) override
    {
        const size_t take = std::min<size_t>(length, m_limit - m_data.size());
        m_data.insert(m_data.end(), (const unsigned char *)data, (const unsigned char *)data + take);
        return m_data.size() < m_limit;
    }

  private:
    std::vector<unsigned char> &m_data;
    const size_t m_limit;
};

struct TreeTotals
{
    uint64_t files = 0;
    uint64_t folders = 0;
    uint64_t bytes = 0;
    bool complete = true;
};

TreeTotals count_tree(FatxFolderReader &reader, uint32_t folder)
{
    TreeTotals totals;
    std::unordered_set<uint32_t> seen; // A folder reached twice is a loop
    std::vector<uint32_t> pending(1, folder);
    while (!pending.empty())
    {
        const uint32_t cluster = pending.back();
        pending.pop_back();
        if (!seen.insert(cluster).second)
        {
            continue;
        }
        std::vector<FatxFolderEntry> entries;
        totals.complete = reader.List(cluster, &entries) == FATX_FOLDER_OK && totals.complete;
        for (const FatxFolderEntry &entry : entries)
        {
            if (entry.directory)
            {
                totals.folders++;
                pending.push_back(entry.first_cluster);
            }
            else
            {
                totals.files++;
                totals.bytes += entry.size;
            }
        }
    }
    return totals;
}

} // namespace

void FatxPane::Open(const Source &src, const Part &part)
{
    m_src = src;
    m_part = part;
    m_path.assign(1, Folder{0, partition_name(part.index)});
    ReadFolder();
}

bool FatxPane::IsStillThere(const Source &current) const
{
    if (current.type != m_src.type || current.path != m_src.path)
    {
        return false;
    }
    for (const Part &part : current.parts)
    {
        if (part.index == m_part.index && part.start == m_part.start && part.sectors == m_part.sectors)
        {
            return part.fits && part.fatx && !part.resizing;
        }
    }
    return false;
}

void FatxPane::ReadFolder()
{
    m_entries.clear();
    m_error.clear();

    SourceIo io;
    if (io.Open(m_src, false, false, &m_error))
    {
        FatxOffsetReader reader(io.Disk(), m_part.start * HDD_SECTOR_SIZE);
        FatxFolderReader folders(reader, m_part.sectors * HDD_SECTOR_SIZE);
        FatxFolderStatus status = folders.Open();
        if (status == FATX_FOLDER_OK)
        {
            FindPathAgain(folders);
            m_label = folders.Label();
            m_cluster_bytes = m_part.usage.cluster_bytes;
            status = folders.List(m_path.back().cluster, &m_entries);
        }
        if (status != FATX_FOLDER_OK)
        {
            m_error = folder_error(status);
        }
    }
    std::sort(m_entries.begin(), m_entries.end(), listed_before);
    m_rows.clear();
    for (const FatxFolderEntry &entry : m_entries)
    {
        m_rows.push_back(row_for(entry));
    }
    m_selected.assign(m_entries.size(), false);
}

void FatxPane::FindPathAgain(FatxFolderReader &folders)
{
    m_path[0].cluster = folders.RootCluster();
    for (size_t depth = 1; depth < m_path.size(); depth++)
    {
        std::vector<FatxFolderEntry> entries;
        folders.List(m_path[depth - 1].cluster, &entries);
        const uint32_t found = find_folder(entries, m_path[depth].name, m_path[depth].cluster);
        if (found == 0)
        {
            m_path.resize(depth);
            return;
        }
        m_path[depth].cluster = found;
    }
}

void FatxPane::Open(int row)
{
    if (!m_entries[row].directory)
    {
        return;
    }
    const FatxFolderEntry entry = m_entries[row];
    m_path.push_back(Folder{entry.first_cluster, entry.name});
    ReadFolder();
}

void FatxPane::GoBackTo(int depth)
{
    m_path.resize(depth + 1);
    ReadFolder();
}

void FatxPane::SetSelected(const std::vector<bool> &selected)
{
    if (selected.size() == m_entries.size())
    {
        m_selected = selected;
    }
}

std::vector<std::string> FatxPane::PathParts() const
{
    std::vector<std::string> parts;
    for (const Folder &folder : m_path)
    {
        parts.push_back(folder.name);
    }
    return parts;
}

int FatxPane::SelectedCount() const
{
    return (int)std::count(m_selected.begin(), m_selected.end(), true);
}

std::vector<FatxFolderEntry> FatxPane::Selected() const
{
    std::vector<FatxFolderEntry> chosen;
    for (size_t i = 0; i < m_entries.size(); i++)
    {
        if (m_selected[i])
        {
            chosen.push_back(m_entries[i]);
        }
    }
    return chosen;
}

std::vector<FatxFolderEntry> FatxPane::ToCopy() const
{
    std::vector<FatxFolderEntry> chosen;
    for (size_t i = 0; i < m_entries.size(); i++)
    {
        if (m_selected[i])
        {
            chosen.push_back(m_entries[i]);
        }
    }
    if (chosen.empty())
    {
        FatxFolderEntry shown = {};
        shown.name = m_path.back().name;
        shown.directory = true;
        shown.first_cluster = m_path.back().cluster;
        chosen.push_back(shown);
    }
    return chosen;
}

FatxImportTarget FatxPane::Here() const
{
    // The path from the root, without the partition's own name
    std::string path;
    for (size_t i = 1; i < m_path.size(); i++)
    {
        path += "\\" + m_path[i].name;
    }
    return FatxImportTarget{m_path.back().cluster, path};
}

void FatxPane::Refresh()
{
    ReadFolder();
}

std::string FatxPane::Status() const
{
    std::string text = pane_counts(m_rows, m_selected);
    if (m_part.usage_ok)
    {
        const uint64_t total = m_part.sectors * HDD_SECTOR_SIZE;
        const uint64_t used = m_part.usage.used_clusters * m_part.usage.cluster_bytes;
        text += "  |  " + size_text(total > used ? total - used : 0) + " free";
    }
    return text + "  |  Label: " + (m_label.empty() ? std::string("(none)") : m_label);
}

void FatxPane::Adopt(const Source &current)
{
    for (const Part &part : current.parts)
    {
        if (part.index == m_part.index && part.start == m_part.start)
        {
            m_part = part;
            m_src = current;
        }
    }
}

bool FatxPane::ReadStart(const FatxFolderEntry &file, size_t limit, std::vector<unsigned char> *data) const
{
    SourceIo io;
    std::string error;
    if (!io.Open(m_src, false, false, &error))
    {
        return false;
    }
    FatxOffsetReader reader(io.Disk(), m_part.start * HDD_SECTOR_SIZE);
    FatxFolderReader folders(reader, m_part.sectors * HDD_SECTOR_SIZE);
    if (folders.Open() != FATX_FOLDER_OK)
    {
        return false;
    }
    data->clear();
    StartSink sink(*data, limit);
    const FatxFolderStatus status = folders.ReadFile(file, sink);
    return status == FATX_FOLDER_OK || data->size() == limit;
}

std::vector<std::string> FatxPane::Describe(const FatxFolderEntry &entry) const
{
    std::vector<std::string> lines = {std::string("Type: ") + (entry.directory ? "folder" : "file")};
    SourceIo io;
    std::string error;
    if (!entry.directory)
    {
        lines.push_back(format("Size: %s (%u bytes)", size_text(entry.size).c_str(), entry.size));
    }
    else if (io.Open(m_src, false, false, &error))
    {
        FatxOffsetReader reader(io.Disk(), m_part.start * HDD_SECTOR_SIZE);
        FatxFolderReader folders(reader, m_part.sectors * HDD_SECTOR_SIZE);
        if (folders.Open() == FATX_FOLDER_OK)
        {
            const TreeTotals totals = count_tree(folders, entry.first_cluster);
            lines.push_back(format("Holds: %" U64_FORMAT " files, %" U64_FORMAT " folders", totals.files, totals.folders));
            lines.push_back("Size: " + size_text(totals.bytes) + (totals.complete ? "" : " (not all of it could be read)"));
        }
    }
    lines.push_back("Modified: " + fatx_time_text(entry.modified_date, entry.modified_time));
    lines.push_back("Folder: " + partition_name(m_part.index) + Here().path + "\\");
    return lines;
}

} // namespace fatxgui
