#ifndef FATXGUI_FATX_PANE_HPP_
#define FATXGUI_FATX_PANE_HPP_

// The browser's right pane: a FATX partition's folders, read only

#include <string>
#include <vector>

#include "browser_pane.hpp"
#include "fatx_folder.hpp"
#include "fatx_import.hpp"
#include "workspace.hpp"

namespace fatxgui
{

class FatxPane : public BrowserPane
{
  public:
    // Shows the partition's root folder
    void Open(const Source &src, const Part &part);
    // Whether the partition is still there as it was (not after a resize)
    bool IsStillThere(const Source &current) const;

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
    void GoBackTo(int depth) override;
    void Refresh() override;
    void SetSelected(const std::vector<bool> &selected) override;
    const std::vector<bool> &Selection() const override
    {
        return m_selected;
    }
    std::string Status() const override;

    // The partition as it is now: a change moved its usage
    void Adopt(const Source &current);
    const FatxFolderEntry &Entry(int row) const
    {
        return m_entries[row];
    }
    // Up to limit bytes from a file's start; false if it can't be read
    bool ReadStart(const FatxFolderEntry &file, size_t limit, std::vector<unsigned char> *data) const;
    // Name, type, size (a folder's with all that's in it) and date
    std::vector<std::string> Describe(const FatxFolderEntry &entry) const;

    const Source &Src() const
    {
        return m_src;
    }
    const Part &Partition() const
    {
        return m_part;
    }
    // A folder is shown (the partition could be read)
    bool Ready() const
    {
        return m_path.back().cluster != 0;
    }
    int SelectedCount() const;
    // The selected entries, or the folder shown when none is
    std::vector<FatxFolderEntry> ToCopy() const;
    // The folder shown, for copies into it
    FatxImportTarget Here() const;
    // The selected entries only
    std::vector<FatxFolderEntry> Selected() const;
    const std::string &Label() const
    {
        return m_label;
    }
    uint32_t ClusterBytes() const
    {
        return m_cluster_bytes;
    }

  private:
    // A folder on the way from the root to the one shown
    struct Folder
    {
        uint32_t cluster; // 0 for the root, until it's read
        std::string name;
    };

    void ReadFolder();
    // The folders' clusters as they are now, from the root down: a rebuilt or
    // resized volume moves them. The path is cut where a folder is gone.
    void FindPathAgain(FatxFolderReader &folders);

    Source m_src;
    Part m_part;
    std::vector<Folder> m_path;
    std::vector<FatxFolderEntry> m_entries;
    std::vector<PaneRow> m_rows;  // Alongside m_entries
    std::vector<bool> m_selected; // Alongside m_entries
    std::string m_error;
    std::string m_label;
    uint32_t m_cluster_bytes = 0;
};

} // namespace fatxgui

#endif // FATXGUI_FATX_PANE_HPP_
