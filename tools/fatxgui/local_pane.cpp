// See local_pane.hpp

#include "local_pane.hpp"

#include "platform.hpp"
#include "text.hpp"

namespace fatxgui
{

namespace
{

#ifdef _WIN32
const char DRIVES_NAME[] = "This PC";
#else
const char DRIVES_NAME[] = "Places";
#endif

PaneRow row_for(const LocalDrive &drive)
{
    PaneRow row;
    row.label = local_drive_text(drive);
    row.kind = PANE_ROW_DRIVE;
    return row;
}

PaneRow row_for(const LocalEntry &entry)
{
    PaneRow row;
    row.label = path_text(entry.name);
    row.kind = entry.directory ? PANE_ROW_FOLDER : PANE_ROW_FILE;
    row.size = entry.directory ? std::string() : size_text(entry.size);
    row.modified = local_time_text(entry.modified);
    row.bytes = entry.size;
    row.modified_key = entry.modified;
    return row;
}

} // namespace

std::string LocalPane::Status() const
{
    if (AtDrives())
    {
        return format("%u drives", (unsigned int)m_drives.size());
    }
    std::string text = pane_counts(m_rows, m_selected);
    std::error_code error;
    const std::filesystem::space_info space = std::filesystem::space(Folder(), error);
    if (!error)
    {
        text += "  |  " + size_text(space.available) + " free";
    }
    return text;
}

void LocalPane::GoTo(const std::filesystem::path &folder)
{
    m_chain.assign(1, folder.root_path().native());
    for (const std::filesystem::path &part : folder.relative_path())
    {
        if (!part.empty())
        {
            m_chain.push_back(part.native());
        }
    }
    ReadFolder();
}

std::filesystem::path LocalPane::PathOf(int row) const
{
    return std::filesystem::path(Folder()) / m_entries[row].name;
}

std::filesystem::path LocalPane::Folder() const
{
    std::filesystem::path folder;
    for (const LocalName &part : m_chain)
    {
        folder /= part;
    }
    return folder;
}

void LocalPane::Refresh()
{
    if (AtDrives())
    {
        ReadDrives();
    }
    else
    {
        ReadFolder();
    }
}

void LocalPane::ReadDrives()
{
    m_error.clear();
    m_entries.clear();
    m_drives = list_local_drives();
    m_selected.clear();
    m_rows.clear();
    for (const LocalDrive &drive : m_drives)
    {
        m_rows.push_back(row_for(drive));
    }
}

void LocalPane::ReadFolder()
{
    m_error.clear();
    list_local_folder(Folder(), &m_entries, &m_error);
    m_rows.clear();
    for (const LocalEntry &entry : m_entries)
    {
        m_rows.push_back(row_for(entry));
    }
    m_selected.assign(m_entries.size(), false);
}

void LocalPane::Open(int row)
{
    if (AtDrives())
    {
        if (m_drives[row].ready)
        {
            GoTo(m_drives[row].root); // A place on Linux is a folder: its parents are on the path
        }
        return;
    }
    if (m_entries[row].directory)
    {
        m_chain.push_back(m_entries[row].name);
        ReadFolder();
    }
}

void LocalPane::SetSelected(const std::vector<bool> &selected)
{
    if (selected.size() == m_entries.size()) // Not the drive list
    {
        m_selected = selected;
    }
}

std::vector<std::filesystem::path> LocalPane::SelectedPaths() const
{
    std::vector<std::filesystem::path> paths;
    const std::filesystem::path folder = Folder();
    for (size_t i = 0; i < m_entries.size(); i++)
    {
        if (m_selected[i])
        {
            paths.push_back(folder / m_entries[i].name);
        }
    }
    return paths;
}

void LocalPane::GoBackTo(int depth)
{
    m_chain.resize(depth);
    Refresh();
}

std::vector<std::string> LocalPane::PathParts() const
{
    std::vector<std::string> parts(1, DRIVES_NAME);
    for (const LocalName &part : m_chain)
    {
        // "C:\" shows as "C:": the path bar puts the backslashes in between
        // (but "/" stays "/")
        const bool root = part.size() > 1 && (part.back() == '\\' || part.back() == '/');
        parts.push_back(path_text(root ? part.substr(0, part.size() - 1) : part));
    }
    return parts;
}

} // namespace fatxgui
