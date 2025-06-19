#ifndef FATXGUI_QT_FILE_BROWSER_HPP_
#define FATXGUI_QT_FILE_BROWSER_HPP_

// A two pane file window, commander style: the PC's places and folders on
// the left, a FATX partition on the right. Its menu, function keys, buttons,
// right-click menu and drag and drop act on the active pane. Copies into the
// partition are checked against the Xbox's limits and asked about first. It
// stays open beside the main window.

#include <QMainWindow>

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "commands.hpp"
#include "fatx_pane.hpp"
#include "local_pane.hpp"
#include "name_rules.hpp"
#include "pane_view.hpp"
#include "workspace.hpp"

class QAction;
class QMenu;
class QPushButton;

namespace fatxgui
{

class FileBrowser : public QMainWindow
{
  public:
    // sync: has the main window show what a command did
    FileBrowser(Commands &commands, std::function<void()> sync, QWidget *owner);

    // Shows the partition's root folder on the right; the left pane stays
    // where it was
    void Open(const Source &src, const Part &part);
    // Shows finished changes, and closes itself once the partition is gone or
    // has changed (after a reload)
    void CatchUp(const Workspace &workspace);

  protected:
    void closeEvent(QCloseEvent *event) override;

  private:
    void CreateMenus();
    QAction *AddAction(QMenu *menu, int id, const QString &text, const QList<QKeySequence> &keys = {});
    void Run(int id);
    void Activate(BrowserSide side);
    // The buttons and menu follow what the active pane selects
    void UpdateButtons();
    void ShowContextMenu();
    void DroppedFromOther(BrowserSide onto);

    // ---- The commands, on the active pane
    bool IsEnabled(int id) const;
    bool OnPc() const
    {
        return m_active == SIDE_PC;
    }
    PaneView &View() const;
    const BrowserPane &Pane() const;
    std::vector<int> Selected() const;
    bool OneFile() const;
    bool PartitionWritable() const;
    void RunCommand(int id);
    void OpenFocused();
    void ViewFile(int row);
    void Copy(bool move);
    void Import(const std::vector<std::filesystem::path> &sources);
    void Rename();
    void NewFolder();
    void Delete();
    void Properties();
    void SelectByPattern();
    void GoToFolder();
    void Label();
    // Asks for a name; false if cancelled
    bool AskName(const NameRule &rule, std::string *name);
    std::vector<std::filesystem::path> SelectedPaths() const;
    std::vector<FatxFolderEntry> SelectedEntries() const;
    void TellFailure(const std::string &what);

    Commands &m_commands;
    const std::function<void()> m_sync;
    LocalPane m_local;
    FatxPane m_fatx;
    PaneView *m_local_view = nullptr;
    PaneView *m_fatx_view = nullptr;
    BrowserSide m_active = SIDE_PARTITION;
    std::map<int, QAction *> m_actions;
    std::map<int, QPushButton *> m_keys;
    QMenu *m_file_menu = nullptr;
    bool m_local_read = false;   // The places are only looked at once it's opened
    int m_copies_to_pc_seen = 0; // Workspace's counts when the panes were read
    int m_copies_to_fatx_seen = 0;
    int m_times_read_seen = 0;
};

} // namespace fatxgui

#endif // FATXGUI_QT_FILE_BROWSER_HPP_
