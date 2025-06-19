#ifndef FATXGUI_BROWSER_ACTIONS_HPP_
#define FATXGUI_BROWSER_ACTIONS_HPP_

// The file browser's commands, on its active pane. Commands are the ids its
// menu, keys, buttons and right-click menu send (ID_FILE_*, ID_MARK_*,
// ID_GO_* and ID_VOLUME_LABEL).

#include <windows.h>

#include <filesystem>
#include <string>
#include <vector>

#include "commands.hpp"
#include "fatx_pane.hpp"
#include "local_pane.hpp"
#include "name_dialog.hpp"
#include "pane_view.hpp"

namespace fatxgui
{

enum BrowserSide
{
    SIDE_PC,
    SIDE_PARTITION
};

struct BrowserPanes
{
    LocalPane &local;
    PaneView &local_view;
    FatxPane &fatx;
    PaneView &fatx_view;
};

class BrowserActions
{
  public:
    // main_window: disabled while a dialog is up
    BrowserActions(Commands &commands, const BrowserPanes &panes, HWND main_window) : m_commands(commands), m_panes(panes), m_main(main_window)
    {
    }

    void SetWindow(HWND window)
    {
        m_window = window;
    }
    BrowserSide Active() const
    {
        return m_active;
    }
    void Activate(BrowserSide side)
    {
        m_active = side;
    }
    bool IsEnabled(int id) const;
    void Run(int id);
    // PC files and folders into the partition's folder shown
    void Import(const std::vector<std::filesystem::path> &sources);

  private:
    bool OnPc() const
    {
        return m_active == SIDE_PC;
    }
    PaneView &View() const;
    const BrowserPane &Pane() const;
    std::vector<int> Selected() const;
    // One file selected, and nothing else
    bool OneFile() const;
    bool PartitionWritable() const;

    void RunFileCommand(int id);
    void RunViewCommand(int id);
    void Open();
    void ViewFile(int row);
    void Copy(bool move);
    void Rename();
    void RenameOnPc(int row);
    void RenameOnPartition(int row);
    void NewFolder();
    void NewFolderOnPc();
    void Delete();
    void DeleteOnPc();
    void Properties();
    void SelectByPattern();
    void GoToFolder();
    void OtherPane();
    void Label();
    // Asks for a name; false if cancelled
    bool AskName(const NameRule &rule, std::string *name);
    std::vector<std::filesystem::path> SelectedPaths() const;
    std::vector<FatxFolderEntry> SelectedEntries() const;
    void TellFailure(const std::string &what);

    Commands &m_commands;
    const BrowserPanes m_panes;
    const HWND m_main;
    HWND m_window = nullptr;
    BrowserSide m_active = SIDE_PARTITION;
};

} // namespace fatxgui

#endif // FATXGUI_BROWSER_ACTIONS_HPP_
