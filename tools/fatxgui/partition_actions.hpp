#ifndef FATXGUI_PARTITION_ACTIONS_HPP_
#define FATXGUI_PARTITION_ACTIONS_HPP_

// What can be done to the selected partition, for the Partition menu, the
// right-click menu and the buttons alike. Commands are the ID_PART_* ids.

#include <windows.h>

#include "commands.hpp"
#include "file_browser.hpp"

namespace fatxgui
{

class PartitionActions
{
  public:
    PartitionActions(Commands &commands, const Workspace &workspace, FileBrowser &browser)
        : m_commands(commands), m_workspace(workspace), m_browser(browser)
    {
    }

    // The selected partition; null if there is none
    const Part *Selected() const;
    bool IsEnabled(int id) const;
    // owner: for the resize dialog
    void Run(int id, HWND owner);
    // Grays what can't be done
    void UpdateMenu(HMENU menu) const;
    // The right-click menu of the selected partition, at the mouse
    void ShowMenu(HWND owner) const;
    // Rebuilds the selected partition with another cluster size
    void Recluster(uint32_t cluster_bytes);

  private:
    void Resize(const Part &part, HWND owner);

    Commands &m_commands;
    const Workspace &m_workspace;
    FileBrowser &m_browser;
};

} // namespace fatxgui

#endif // FATXGUI_PARTITION_ACTIONS_HPP_
