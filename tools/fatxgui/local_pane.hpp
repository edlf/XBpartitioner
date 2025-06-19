#ifndef FATXGUI_LOCAL_PANE_HPP_
#define FATXGUI_LOCAL_PANE_HPP_

// The browser's left pane: the PC's drives (on Linux: the home folder, the
// root and mounted drives), then their folders. Copies from the
// right pane land in the folder shown; the selection can go the other way.

#include <filesystem>
#include <string>
#include <vector>

#include "browser_pane.hpp"
#include "local_folder.hpp"

namespace fatxgui
{

class LocalPane : public BrowserPane
{
  public:
    std::vector<std::string> PathParts() const override;
    const std::vector<PaneRow> &Rows() const override
    {
        return m_rows;
    }
    const std::string &Error() const override
    {
        return m_error;
    }
    void Open(int row) override;
    // Depth 0 is the drive list, 1 the drive's root, and so on
    void GoBackTo(int depth) override;
    void Refresh() override;
    void SetSelected(const std::vector<bool> &selected) override;
    const std::vector<bool> &Selection() const override
    {
        return m_selected;
    }
    std::string Status() const override;

    // Shows a folder given by its full path
    void GoTo(const std::filesystem::path &folder);
    // A row's full path; not at the drive list
    std::filesystem::path PathOf(int row) const;

    // The drive list is shown, not a folder
    bool AtDrives() const
    {
        return m_chain.empty();
    }
    // "C:\Games\Halo", "/home/me/Games"
    std::filesystem::path Folder() const;
    // The selected files and folders (none at the drive list)
    std::vector<std::filesystem::path> SelectedPaths() const;

  private:
    void ReadDrives();
    void ReadFolder();

    // The drive, then each folder down to the one shown; empty for the drives
    std::vector<LocalName> m_chain;
    std::vector<LocalDrive> m_drives;
    std::vector<LocalEntry> m_entries;
    std::vector<PaneRow> m_rows; // Drives or entries, whichever is shown
    std::vector<bool> m_selected; // Alongside m_entries
    std::string m_error;
};

} // namespace fatxgui

#endif // FATXGUI_LOCAL_PANE_HPP_
