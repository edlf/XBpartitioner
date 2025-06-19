#define NOMINMAX
#include "pane_view.hpp"

#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>

#include <algorithm>

#include "text.hpp"
#include "win_controls.hpp"

#pragma comment(lib, "shlwapi.lib")

namespace fatxgui
{

namespace
{

const UINT ICON_FLAGS = SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES;

// The shell's small icon for a name: by its kind, without touching the disk
int icon_for(const std::string &name, PaneRowKind kind)
{
    if (kind == PANE_ROW_DRIVE)
    {
        SHSTOCKICONINFO stock = {sizeof(stock)};
        SHGetStockIconInfo(SIID_DRIVEFIXED, SHGSI_SYSICONINDEX, &stock);
        return stock.iSysImageIndex;
    }
    SHFILEINFOW info = {};
    const DWORD attributes = kind == PANE_ROW_FOLDER ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    SHGetFileInfoW(wide(name).c_str(), attributes, &info, sizeof(info), ICON_FLAGS);
    return info.iIcon;
}

HIMAGELIST system_small_icons()
{
    SHFILEINFOW info = {};
    return (HIMAGELIST)SHGetFileInfoW(L"x", FILE_ATTRIBUTE_NORMAL, &info, sizeof(info), ICON_FLAGS);
}

// Folders first, then by the column: name, size or date
class RowOrder
{
  public:
    RowOrder(const std::vector<PaneRow> &rows, int column, bool descending) : m_rows(rows), m_column(column), m_descending(descending)
    {
    }
    bool operator()(int left, int right) const
    {
        const PaneRow &a = m_rows[left];
        const PaneRow &b = m_rows[right];
        if ((a.kind == PANE_ROW_FILE) != (b.kind == PANE_ROW_FILE))
        {
            return b.kind == PANE_ROW_FILE;
        }
        return m_descending ? Before(b, a) : Before(a, b);
    }

  private:
    bool Before(const PaneRow &a, const PaneRow &b) const
    {
        if (m_column == 1 && a.bytes != b.bytes)
        {
            return a.bytes < b.bytes;
        }
        if (m_column == 2 && a.modified_key != b.modified_key)
        {
            return a.modified_key < b.modified_key;
        }
        return StrCmpLogicalW(wide(a.label).c_str(), wide(b.label).c_str()) < 0;
    }

    const std::vector<PaneRow> &m_rows;
    const int m_column;
    const bool m_descending;
};

} // namespace

HWND PaneView::Item(Id id) const
{
    return GetDlgItem(m_parent, m_first_id + id);
}

HWND PaneView::List() const
{
    return Item(ID_LIST);
}

void PaneView::Create(HWND parent)
{
    m_parent = parent;
    make_button(parent, L"Up", m_first_id + ID_UP);
    make_button(parent, L"Refresh", m_first_id + ID_REFRESH);
    make_control(parent, ControlSpec{WC_LINK, L"", WS_TABSTOP | LWS_NOPREFIX, m_first_id + ID_PATH});
    make_label(parent, m_first_id + ID_ERROR);
    const HWND list = make_list(parent, m_first_id + ID_LIST, LVS_SHAREIMAGELISTS);
    add_column(list, ListColumn{L"Name", 230, LVCFMT_LEFT});
    add_column(list, ListColumn{L"Size", 80, LVCFMT_RIGHT});
    add_column(list, ListColumn{L"Modified", 120, LVCFMT_LEFT});
    ListView_SetImageList(list, system_small_icons(), LVSIL_SMALL);
    make_label(parent, m_first_id + ID_STATUS);
}

// The bar on top, an error under it when there is one, the list, the status
void PaneView::Place(const RECT &where)
{
    m_where = where;
    const int gap = scaled(m_parent, 6);
    const int bar = scaled(m_parent, 26);
    const int status = scaled(m_parent, 20);
    const int up_width = button_width(Item(ID_UP));
    const int refresh_width = button_width(Item(ID_REFRESH));
    int x = where.left;
    place(Item(ID_UP), RECT{x, where.top, x + up_width, where.top + bar});
    x += up_width + gap;
    place(Item(ID_REFRESH), RECT{x, where.top, x + refresh_width, where.top + bar});
    x += refresh_width + gap;
    place(Item(ID_PATH), RECT{x, where.top + gap, where.right, where.top + bar});

    int top = where.top + bar + gap;
    const bool failed = !m_pane.Error().empty();
    show_control(Item(ID_ERROR), failed);
    if (failed)
    {
        place(Item(ID_ERROR), RECT{where.left, top, where.right, top + bar});
        top += bar;
    }
    place(Item(ID_LIST), RECT{where.left, top, where.right, where.bottom - status - gap / 2});
    place(Item(ID_STATUS), RECT{where.left, where.bottom - status, where.right, where.bottom});
    ShowPath(); // What fits changed
}

bool PaneView::AtRoot() const
{
    return m_pane.PathParts().size() < 2;
}

void PaneView::Sort()
{
    const std::vector<PaneRow> &rows = m_pane.Rows();
    m_order.clear();
    for (int i = 0; i < (int)rows.size(); i++)
    {
        m_order.push_back(i);
    }
    const bool drives = !rows.empty() && rows[0].kind == PANE_ROW_DRIVE;
    if (!drives) // Drives keep their letters' order
    {
        std::sort(m_order.begin(), m_order.end(), RowOrder(rows, m_sort_column, m_descending));
    }
    if (!AtRoot())
    {
        m_order.insert(m_order.begin(), PARENT_ROW);
    }
}

void PaneView::Update(const std::string &focus_name)
{
    m_updating = true;
    set_text(Item(ID_ERROR), m_pane.Error());
    Sort();
    FillList();
    ShowSortArrow();
    EnableWindow(Item(ID_UP), !AtRoot());
    Place(m_where);
    Focus(focus_name);
    m_updating = false;
    ReadSelection();
}

void PaneView::Reload()
{
    const std::string focused = FocusedName();
    m_pane.Refresh();
    Update(focused);
}

void PaneView::ShowPath()
{
    const std::vector<std::string> parts = m_pane.PathParts();
    const size_t first = FirstShownPart(parts);
    std::string text;
    for (size_t i = 0; i < parts.size(); i = i == 0 ? first : i + 1)
    {
        const bool last = i + 1 == parts.size();
        text += last ? parts[i] : format("<a id=\"%u\">", (unsigned)i) + parts[i] + "</a>  \\  ";
        if (i == 0 && first > 1)
        {
            text += "...  \\  ";
        }
    }
    set_text(Item(ID_PATH), text);
}

// A long path keeps its root and as many of its last folders as fit
size_t PaneView::FirstShownPart(const std::vector<std::string> &parts) const
{
    const HWND link = Item(ID_PATH);
    RECT room;
    GetClientRect(link, &room);
    const HDC dc = GetDC(link);
    const HGDIOBJ previous = SelectObject(dc, (HFONT)SendMessageW(link, WM_GETFONT, 0, 0));
    size_t first = 1;
    for (; first + 1 < parts.size(); first++)
    {
        std::string shown = parts[0] + (first > 1 ? "  \\  ..." : "");
        for (size_t i = first; i < parts.size(); i++)
        {
            shown += "  \\  " + parts[i];
        }
        const std::wstring text = wide(shown);
        SIZE size;
        GetTextExtentPoint32W(dc, text.c_str(), (int)text.size(), &size);
        if (size.cx <= room.right)
        {
            break;
        }
    }
    SelectObject(dc, previous);
    ReleaseDC(link, dc);
    return first;
}

void PaneView::FillList()
{
    const HWND list = List();
    const std::vector<PaneRow> &rows = m_pane.Rows();
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(list);
    ListView_SetItemCount(list, (int)m_order.size());
    for (int i = 0; i < (int)m_order.size(); i++)
    {
        const bool parent = m_order[i] == PARENT_ROW;
        const std::string name = parent ? std::string("..") : rows[m_order[i]].label;
        const std::wstring label = wide(name);
        LVITEMW item = {};
        item.mask = LVIF_TEXT | LVIF_IMAGE;
        item.iItem = i;
        item.pszText = const_cast<wchar_t *>(label.c_str());
        item.iImage = icon_for(parent ? std::string("folder") : name, parent ? PANE_ROW_FOLDER : rows[m_order[i]].kind);
        ListView_InsertItem(list, &item);
        if (!parent)
        {
            set_cell(list, i, 1, rows[m_order[i]].size);
            set_cell(list, i, 2, rows[m_order[i]].modified);
        }
    }
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
}

void PaneView::ShowSortArrow()
{
    const HWND header = ListView_GetHeader(List());
    for (int column = 0; column < Header_GetItemCount(header); column++)
    {
        HDITEMW item = {};
        item.mask = HDI_FORMAT;
        Header_GetItem(header, column, &item);
        item.fmt &= ~(HDF_SORTUP | HDF_SORTDOWN);
        if (column == m_sort_column)
        {
            item.fmt |= m_descending ? HDF_SORTDOWN : HDF_SORTUP;
        }
        Header_SetItem(header, column, &item);
    }
}

int PaneView::FocusedRow() const
{
    const int item = ListView_GetNextItem(List(), -1, LVNI_FOCUSED);
    return item < 0 || item >= (int)m_order.size() ? PARENT_ROW : m_order[item];
}

std::string PaneView::FocusedName() const
{
    const int row = FocusedRow();
    return row < 0 ? std::string() : m_pane.Rows()[row].label;
}

// The cursor on that name, or on the first row: focused, not selected
void PaneView::Focus(const std::string &name)
{
    int target = 0;
    for (int i = 0; i < (int)m_order.size(); i++)
    {
        if (m_order[i] != PARENT_ROW && m_pane.Rows()[m_order[i]].label == name)
        {
            target = i;
        }
    }
    ListView_SetItemState(List(), target, LVIS_FOCUSED, LVIS_FOCUSED);
    ListView_EnsureVisible(List(), target, FALSE);
}

std::vector<int> PaneView::SelectedRows() const
{
    std::vector<int> rows;
    for (int item = selected_row(List()); item >= 0; item = ListView_GetNextItem(List(), item, LVNI_SELECTED))
    {
        if (item < (int)m_order.size() && m_order[item] != PARENT_ROW)
        {
            rows.push_back(m_order[item]);
        }
    }
    return rows;
}

void PaneView::ReadSelection()
{
    std::vector<bool> selected(m_pane.Rows().size(), false);
    for (const int row : SelectedRows())
    {
        selected[row] = true;
    }
    m_pane.SetSelected(selected);
    set_text(Item(ID_STATUS), m_pane.Status());
}

int PaneView::Activate(int item)
{
    if (item < 0 || item >= (int)m_order.size())
    {
        return -1;
    }
    const int row = m_order[item];
    if (row == PARENT_ROW)
    {
        Up();
        return -1;
    }
    if (m_pane.Rows()[row].kind == PANE_ROW_FILE)
    {
        return row;
    }
    m_pane.Open(row);
    Update();
    return -1;
}

int PaneView::OpenFocused()
{
    return Activate(ListView_GetNextItem(List(), -1, LVNI_FOCUSED));
}

// The cursor lands on the folder just left
void PaneView::Up()
{
    const std::vector<std::string> parts = m_pane.PathParts();
    if (parts.size() < 2)
    {
        return;
    }
    m_pane.GoBackTo((int)parts.size() - 2);
    Update(parts.back());
}

void PaneView::Root()
{
    m_pane.GoBackTo(0);
    Update();
}

void PaneView::SetListSelection(int item, bool selected)
{
    if (m_order[item] != PARENT_ROW)
    {
        ListView_SetItemState(List(), item, selected ? LVIS_SELECTED : 0, LVIS_SELECTED);
    }
}

void PaneView::SelectAll(bool selected)
{
    m_updating = true;
    for (int item = 0; item < (int)m_order.size(); item++)
    {
        SetListSelection(item, selected);
    }
    m_updating = false;
    ReadSelection();
}

void PaneView::InvertSelection()
{
    m_updating = true;
    for (int item = 0; item < (int)m_order.size(); item++)
    {
        SetListSelection(item, ListView_GetItemState(List(), item, LVIS_SELECTED) == 0);
    }
    m_updating = false;
    ReadSelection();
}

void PaneView::SelectMatching(const std::wstring &pattern)
{
    m_updating = true;
    for (int item = 0; item < (int)m_order.size(); item++)
    {
        if (m_order[item] != PARENT_ROW && PathMatchSpecW(wide(m_pane.Rows()[m_order[item]].label).c_str(), pattern.c_str()))
        {
            SetListSelection(item, true);
        }
    }
    m_updating = false;
    ReadSelection();
}

void PaneView::SetPathFont(HFONT font)
{
    SendMessageW(Item(ID_PATH), WM_SETFONT, (WPARAM)font, TRUE);
    ShowPath();
}

// Again the same column: the other way round
void PaneView::SortBy(int column)
{
    m_descending = column == m_sort_column && !m_descending;
    m_sort_column = column;
    Update(FocusedName());
}

bool PaneView::OnCommand(int id)
{
    if (id == m_first_id + ID_UP)
    {
        Up();
        return true;
    }
    if (id == m_first_id + ID_REFRESH)
    {
        Reload();
        return true;
    }
    return false;
}

bool PaneView::OnNotify(const NMHDR &header)
{
    if (m_updating)
    {
        return false;
    }
    if ((int)header.idFrom == m_first_id + ID_PATH && (header.code == NM_CLICK || header.code == NM_RETURN))
    {
        m_pane.GoBackTo(_wtoi(((const NMLINK &)header).item.szID));
        Update();
        return true;
    }
    if ((int)header.idFrom != m_first_id + ID_LIST)
    {
        return false;
    }
    if (header.code == LVN_COLUMNCLICK)
    {
        SortBy(((const NMLISTVIEW &)header).iSubItem);
        return true;
    }
    if (header.code == LVN_ITEMCHANGED || header.code == LVN_ODSTATECHANGED)
    {
        ReadSelection();
        return true;
    }
    return false;
}

} // namespace fatxgui
