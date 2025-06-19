#ifndef FATXGUI_FILE_BROWSER_HPP_
#define FATXGUI_FILE_BROWSER_HPP_

// A two pane file window, commander style: the PC's drives and folders on the
// left, a FATX partition on the right. Its menu, function keys, buttons,
// right-click menu and drag and drop act on the active pane (see
// browser_actions.hpp). Copies into the partition are checked against the
// Xbox's limits and asked about first. It stays open beside the main window.

#include <windows.h>

#include "browser_actions.hpp"
#include "commands.hpp"
#include "fatx_pane.hpp"
#include "local_pane.hpp"
#include "pane_view.hpp"
#include "win_controls.hpp"
#include "workspace.hpp"

namespace fatxgui
{

class FileBrowser
{
  public:
    // owner: the window it belongs to, sent WM_FATXGUI_SYNC after a command
    FileBrowser(Commands &commands, HWND owner);
    ~FileBrowser();
    FileBrowser(const FileBrowser &) = delete;
    FileBrowser &operator=(const FileBrowser &) = delete;

    // Shows the partition's root folder on the right; the left pane stays
    // where it was
    void Open(const Source &src, const Part &part);
    // Shows finished changes, and closes itself once the partition is gone or
    // has changed (after a reload)
    void CatchUp(const Workspace &workspace);
    // Null while it's closed
    HWND Window() const
    {
        return m_window;
    }
    // Keyboard handling for a message of the loop; true if it was handled
    bool Translate(MSG &message);

  private:
    static LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT Handle(UINT message, WPARAM wparam, LPARAM lparam);
    void CreateWindowOnce();
    void CreateControls();
    void ApplyFont();
    void Layout();
    void LayoutKeys(const RECT &where);
    void OnCommand(int id);
    void OnNotify(const NMHDR &header);
    // Enter and Backspace act on a list; Tab goes to the other one
    bool OnListKey(const MSG &message);
    void Run(int id);
    void Activate(BrowserSide side);
    void ShowContextMenu();
    void UpdateMenu(HMENU menu) const;
    // The buttons follow what the active pane selects
    void UpdateButtons();
    void BeginDrag(BrowserSide from);
    void Drag();
    void EndDrag();
    bool OverOtherPane() const;
    void OnDrop(HDROP drop);
    PaneView &ViewOf(BrowserSide side);
    // The main window shows what the command did
    void Sync() const;
    HWND Item(int id) const
    {
        return GetDlgItem(m_window, id);
    }

    Commands &m_commands;
    const HWND m_owner;
    HWND m_window = nullptr;
    HACCEL m_accelerators = nullptr;
    UiFont m_font;
    LocalPane m_local;
    FatxPane m_fatx;
    PaneView m_local_view;
    PaneView m_fatx_view;
    BrowserActions m_actions;
    bool m_dragging = false;
    BrowserSide m_drag_from = SIDE_PC;
    bool m_local_read = false;   // Drives are only looked at once it's opened
    int m_copies_to_pc_seen = 0; // Workspace's counts when the panes were read
    int m_copies_to_fatx_seen = 0;
    int m_times_read_seen = 0;
};

} // namespace fatxgui

#endif // FATXGUI_FILE_BROWSER_HPP_
