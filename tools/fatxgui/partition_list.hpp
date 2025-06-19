#ifndef FATXGUI_PARTITION_LIST_HPP_
#define FATXGUI_PARTITION_LIST_HPP_

// The partitions as a table; the selected row is the workspace's selection

#include <windows.h>
#include <commctrl.h>

#include <string>
#include <vector>

#include "workspace.hpp"

namespace fatxgui
{

class PartitionList
{
  public:
    explicit PartitionList(Workspace &workspace) : m_workspace(workspace)
    {
    }
    PartitionList(const PartitionList &) = delete;
    PartitionList &operator=(const PartitionList &) = delete;

    void Create(HWND parent, int id);
    HWND Window() const
    {
        return m_list;
    }
    // The file system column takes the width the others leave
    void FitColumns() const;
    // Shows the workspace's partitions and selection
    void Update();
    // True if the user selected another partition
    bool OnNotify(const NMHDR &header);
    // For NM_CUSTOMDRAW: broken partitions say so in red
    LRESULT Draw(NMLVCUSTOMDRAW &draw) const;

  private:
    static std::vector<std::string> Cells(const Part &part);
    void Fill();

    Workspace &m_workspace;
    HWND m_list = nullptr;
    std::vector<std::vector<std::string>> m_shown; // Refilled only when it changes
    bool m_updating = false;
};

} // namespace fatxgui

#endif // FATXGUI_PARTITION_LIST_HPP_
