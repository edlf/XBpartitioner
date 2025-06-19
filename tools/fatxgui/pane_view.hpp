#ifndef FATXGUI_PANE_VIEW_HPP_
#define FATXGUI_PANE_VIEW_HPP_

// One pane's controls: Up, Refresh, the path as links back to its parts, the
// list, like Explorer's, and a status line. The list is sorted by the column
// clicked, folders first, with ".." on top below the root. Ids: the pane's
// first id and the ones after it.

#include <windows.h>
#include <commctrl.h>

#include <string>
#include <vector>

#include "browser_pane.hpp"

namespace fatxgui
{

class PaneView
{
  public:
    PaneView(BrowserPane &pane, int first_id) : m_pane(pane), m_first_id(first_id)
    {
    }
    PaneView(const PaneView &) = delete;
    PaneView &operator=(const PaneView &) = delete;

    void Create(HWND parent);
    void Place(const RECT &where);
    // Shows what the pane has now, the cursor on the row of that name
    void Update(const std::string &focus_name = std::string());
    // Reads the folder again, the cursor staying where it was
    void Reload();
    // True if it was one of this view's buttons
    bool OnCommand(int id);
    // True if the pane changed or the selection did
    bool OnNotify(const NMHDR &header);

    HWND List() const;
    // Bold marks the pane the commands act on
    void SetPathFont(HFONT font);

    // The pane's rows that are selected, in the list's order
    std::vector<int> SelectedRows() const;
    // The pane's row under the cursor; -1 if none, or ".."
    int FocusedRow() const;
    // Enter: opens what's under the cursor. -1, or the file's row.
    int OpenFocused();
    void Up();
    void Root();
    void SelectAll(bool selected);
    void InvertSelection();
    // Adds the names that match, with * and ?
    void SelectMatching(const std::wstring &pattern);

  private:
    enum Id
    {
        ID_UP,
        ID_REFRESH,
        ID_PATH,
        ID_ERROR,
        ID_LIST,
        ID_STATUS
    };
    static const int PARENT_ROW = -1; // ".."

    HWND Item(Id id) const;
    void Sort();
    void FillList();
    void ShowPath();
    // The first part after the root that's shown: those before it don't fit
    size_t FirstShownPart(const std::vector<std::string> &parts) const;
    void ShowSortArrow();
    void ReadSelection();
    void SortBy(int column);
    void SetListSelection(int item, bool selected);
    bool AtRoot() const;
    std::string FocusedName() const;
    void Focus(const std::string &name);
    // -1, or the file's row
    int Activate(int item);

    BrowserPane &m_pane;
    const int m_first_id;
    HWND m_parent = nullptr;
    RECT m_where = {};
    std::vector<int> m_order; // The pane's row for each list item
    int m_sort_column = 0;
    bool m_descending = false;
    bool m_updating = false;
};

} // namespace fatxgui

#endif // FATXGUI_PANE_VIEW_HPP_
