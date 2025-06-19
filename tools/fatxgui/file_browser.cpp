// The two pane file window, see file_browser.hpp

#define NOMINMAX
#include "file_browser.hpp"

#include <shellapi.h>

#include "job_runner.hpp"
#include "resource.h"
#include "text.hpp"
#include "windows_shell.hpp"

namespace fatxgui
{

namespace
{

const wchar_t CLASS_NAME[] = L"fatxgui_browser";
const int MARGIN = 10;
const int KEY_BAR_HEIGHT = 28;

struct KeyButton
{
    int id;
    const wchar_t *text;
};
const KeyButton KEY_BUTTONS[] = {{ID_FILE_RENAME, L"F2 Rename"},
                                 {ID_FILE_VIEW, L"F3 View"},
                                 {ID_FILE_EDIT, L"F4 Edit"},
                                 {ID_FILE_COPY, L"F5 Copy"},
                                 {ID_FILE_MOVE, L"F6 Move"},
                                 {ID_FILE_NEW_FOLDER, L"F7 New folder"},
                                 {ID_FILE_DELETE, L"F8 Delete"}};
const int KEY_BUTTON_COUNT = (int)(sizeof(KEY_BUTTONS) / sizeof(KEY_BUTTONS[0]));

void register_browser_class(WNDPROC procedure)
{
    WNDCLASSEXW type = {sizeof(type)};
    type.lpfnWndProc = procedure;
    type.hInstance = GetModuleHandleW(nullptr);
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    type.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    type.lpszMenuName = MAKEINTRESOURCEW(IDR_BROWSER_MENU);
    type.lpszClassName = CLASS_NAME;
    RegisterClassExW(&type); // Fails harmlessly once registered
}

} // namespace

FileBrowser::FileBrowser(Commands &commands, HWND owner)
    : m_commands(commands), m_owner(owner), m_local_view(m_local, IDC_LOCAL_PANE), m_fatx_view(m_fatx, IDC_FATX_PANE),
      m_actions(commands, BrowserPanes{m_local, m_local_view, m_fatx, m_fatx_view}, owner)
{
}

FileBrowser::~FileBrowser()
{
    if (m_window != nullptr && IsWindow(m_window))
    {
        DestroyWindow(m_window);
    }
}

void FileBrowser::Open(const Source &src, const Part &part)
{
    CreateWindowOnce();
    m_fatx.Open(src, part);
    if (!m_local_read)
    {
        m_local_read = true;
        m_local.Refresh();
    }
    set_text(m_window, "Files: PC and " + partition_name(m_fatx.Partition().index));
    m_local_view.Update();
    m_fatx_view.Update();
    ShowWindow(m_window, IsIconic(m_window) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow(m_window);
    SetFocus(m_fatx_view.List());
    Activate(SIDE_PARTITION);
}

void FileBrowser::CreateWindowOnce()
{
    if (m_window != nullptr)
    {
        return;
    }
    register_browser_class(Procedure);
    m_accelerators = LoadAcceleratorsW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_BROWSER_ACCELERATORS));
    CreateWindowExW(WS_EX_CONTROLPARENT,
                    CLASS_NAME,
                    L"",
                    WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                    CW_USEDEFAULT,
                    CW_USEDEFAULT,
                    CW_USEDEFAULT,
                    CW_USEDEFAULT,
                    m_owner,
                    nullptr,
                    GetModuleHandleW(nullptr),
                    this);
    m_actions.SetWindow(m_window);
    CreateControls();
    ApplyFont();
    SetWindowPos(m_window, nullptr, 0, 0, scaled(m_window, 1040), scaled(m_window, 660), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    center_over_owner(m_window);
}

void FileBrowser::CreateControls()
{
    m_local_view.Create(m_window);
    m_fatx_view.Create(m_window);
    forward_dropped_files(m_fatx_view.List()); // Only the partition's side takes files
    for (const KeyButton &button : KEY_BUTTONS)
    {
        make_button(m_window, button.text, button.id);
    }
}

void FileBrowser::ApplyFont()
{
    m_font.Create(m_window);
    m_font.ApplyToChildren(m_window);
}

// Two panes side by side, the function keys across the bottom
void FileBrowser::Layout()
{
    if (Item(ID_FILE_DELETE) == nullptr)
    {
        return;
    }
    RECT area;
    GetClientRect(m_window, &area);
    InflateRect(&area, -scaled(m_window, MARGIN), -scaled(m_window, MARGIN));
    const int half_gap = scaled(m_window, MARGIN) / 2;
    const int middle = (area.left + area.right) / 2;
    const int keys_top = area.bottom - scaled(m_window, KEY_BAR_HEIGHT);

    m_local_view.Place(RECT{area.left, area.top, middle - half_gap, keys_top - half_gap});
    m_fatx_view.Place(RECT{middle + half_gap, area.top, area.right, keys_top - half_gap});
    LayoutKeys(RECT{area.left, keys_top, area.right, area.bottom});
    InvalidateRect(m_window, nullptr, TRUE);
}

void FileBrowser::LayoutKeys(const RECT &where)
{
    const int gap = scaled(m_window, 4);
    const int width = (where.right - where.left - gap * (KEY_BUTTON_COUNT - 1)) / KEY_BUTTON_COUNT;
    int x = where.left;
    for (const KeyButton &button : KEY_BUTTONS)
    {
        place(Item(button.id), RECT{x, where.top, x + width, where.bottom});
        x += width + gap;
    }
}

void FileBrowser::CatchUp(const Workspace &workspace)
{
    if (m_window == nullptr)
    {
        return;
    }
    if (!m_fatx.IsStillThere(workspace.src))
    {
        DestroyWindow(m_window);
        return;
    }
    m_fatx.Adopt(workspace.src);
    if (workspace.copies_to_pc != m_copies_to_pc_seen)
    {
        m_copies_to_pc_seen = workspace.copies_to_pc;
        m_local_view.Reload();
    }
    if (workspace.copies_to_fatx != m_copies_to_fatx_seen || workspace.times_read != m_times_read_seen)
    {
        m_times_read_seen = workspace.times_read;
        m_copies_to_fatx_seen = workspace.copies_to_fatx;
        m_fatx_view.Reload();
    }
    UpdateButtons();
}

PaneView &FileBrowser::ViewOf(BrowserSide side)
{
    return side == SIDE_PC ? m_local_view : m_fatx_view;
}

void FileBrowser::Activate(BrowserSide side)
{
    m_actions.Activate(side);
    m_local_view.SetPathFont(side == SIDE_PC ? m_font.Bold() : m_font.Normal());
    m_fatx_view.SetPathFont(side == SIDE_PARTITION ? m_font.Bold() : m_font.Normal());
    UpdateButtons();
}

void FileBrowser::UpdateButtons()
{
    for (const KeyButton &button : KEY_BUTTONS)
    {
        EnableWindow(Item(button.id), m_actions.IsEnabled(button.id));
    }
}

void FileBrowser::UpdateMenu(HMENU menu) const
{
    for (int id = ID_BROWSER_FIRST; id <= ID_BROWSER_LAST; id++)
    {
        EnableMenuItem(menu, id, MF_BYCOMMAND | (m_actions.IsEnabled(id) ? MF_ENABLED : MF_GRAYED));
    }
}

// The File menu's commands, at the mouse
void FileBrowser::ShowContextMenu()
{
    const HMENU menu = GetSubMenu(GetMenu(m_window), 0);
    UpdateMenu(menu);
    POINT at;
    GetCursorPos(&at);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, at.x, at.y, 0, m_window, nullptr);
}

void FileBrowser::Sync() const
{
    PostMessageW(m_owner, WM_FATXGUI_SYNC, 0, 0);
}

void FileBrowser::Run(int id)
{
    m_actions.Run(id);
    if (m_window != nullptr)
    {
        Activate(m_actions.Active());
    }
    Sync();
}

void FileBrowser::OnCommand(int id)
{
    if (m_local_view.OnCommand(id) || m_fatx_view.OnCommand(id))
    {
        UpdateButtons();
    }
    else if (id == IDCANCEL || id == ID_BROWSER_CLOSE) // Esc
    {
        DestroyWindow(m_window);
    }
    else if (id == IDOK) // Enter on a button
    {
        click_focused_button();
    }
    else if (id >= ID_BROWSER_FIRST && id <= ID_BROWSER_LAST)
    {
        SetFocus(ViewOf(m_actions.Active()).List()); // Not the button clicked
        Run(id);
    }
}

void FileBrowser::OnNotify(const NMHDR &header)
{
    const bool local = header.hwndFrom == m_local_view.List();
    const bool list = local || header.hwndFrom == m_fatx_view.List();
    if (list && (header.code == NM_SETFOCUS || header.code == NM_CLICK || header.code == NM_RCLICK))
    {
        Activate(local ? SIDE_PC : SIDE_PARTITION);
    }
    if (list && header.code == NM_DBLCLK)
    {
        Run(ID_FILE_OPEN);
        return;
    }
    if (list && header.code == NM_RCLICK)
    {
        ShowContextMenu();
        return;
    }
    if (list && header.code == LVN_BEGINDRAG)
    {
        BeginDrag(local ? SIDE_PC : SIDE_PARTITION);
        return;
    }
    if (m_local_view.OnNotify(header) || m_fatx_view.OnNotify(header))
    {
        UpdateButtons();
    }
}

void FileBrowser::BeginDrag(BrowserSide from)
{
    if (ViewOf(from).SelectedRows().empty()) // The ".." row: would copy the whole folder
    {
        return;
    }
    m_dragging = true;
    m_drag_from = from;
    Activate(from);
    SetCapture(m_window);
}

bool FileBrowser::OverOtherPane() const
{
    POINT at;
    GetCursorPos(&at);
    const HWND other = m_drag_from == SIDE_PC ? m_fatx_view.List() : m_local_view.List();
    const HWND under = WindowFromPoint(at);
    return under == other || IsChild(other, under);
}

void FileBrowser::Drag()
{
    if (m_dragging)
    {
        SetCursor(LoadCursorW(nullptr, OverOtherPane() && m_actions.IsEnabled(ID_FILE_COPY) ? IDC_HAND : IDC_NO));
    }
}

// Dropped on the other pane: a copy
void FileBrowser::EndDrag()
{
    if (!m_dragging)
    {
        return;
    }
    const bool copy = OverOtherPane();
    m_dragging = false;
    ReleaseCapture();
    if (copy)
    {
        Run(ID_FILE_COPY);
    }
}

// Files from Explorer, dropped on the partition's list, go into its folder
void FileBrowser::OnDrop(HDROP drop)
{
    const std::vector<std::filesystem::path> sources = dropped_files(drop);
    if (IsWindowEnabled(m_window))
    {
        m_actions.Import(sources);
        Sync();
    }
}

bool FileBrowser::OnListKey(const MSG &message)
{
    const bool local = message.hwnd == m_local_view.List();
    if ((!local && message.hwnd != m_fatx_view.List()) || GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0)
    {
        return false;
    }
    m_actions.Activate(local ? SIDE_PC : SIDE_PARTITION);
    switch (message.wParam)
    {
    case VK_RETURN:
        Run(ID_FILE_OPEN);
        return true;
    case VK_BACK:
        Run(ID_GO_UP);
        return true;
    case VK_TAB:
        if (GetKeyState(VK_SHIFT) < 0)
        {
            return false; // Shift+Tab goes through every control
        }
        Run(ID_GO_OTHER_PANE);
        return true;
    default:
        return false;
    }
}

bool FileBrowser::Translate(MSG &message)
{
    if (m_window == nullptr || (message.hwnd != m_window && !IsChild(m_window, message.hwnd)))
    {
        return false;
    }
    if (message.message == WM_KEYDOWN && OnListKey(message))
    {
        return true;
    }
    return TranslateAcceleratorW(m_window, m_accelerators, &message) || IsDialogMessageW(m_window, &message);
}

LRESULT FileBrowser::Handle(UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message)
    {
    case WM_SIZE:
        Layout();
        return 0;
    case WM_COMMAND:
        OnCommand(LOWORD(wparam));
        return 0;
    case WM_NOTIFY:
        OnNotify(*(const NMHDR *)lparam);
        return 0;
    case WM_INITMENUPOPUP:
        UpdateMenu((HMENU)wparam);
        return 0;
    case WM_MOUSEMOVE:
        Drag();
        return 0;
    case WM_LBUTTONUP:
        EndDrag();
        return 0;
    case WM_CAPTURECHANGED:
        m_dragging = false;
        return 0;
    case WM_DROPFILES:
        OnDrop((HDROP)wparam);
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lparam)->ptMinTrackSize = POINT{scaled(m_window, 820), scaled(m_window, 440)};
        return 0;
    case WM_DPICHANGED:
        ApplyFont();
        place(m_window, *(const RECT *)lparam);
        return 0;
    case WM_DESTROY:
        SetForegroundWindow(m_owner);
        m_window = nullptr;
        return 0;
    default:
        return DefWindowProcW(m_window, message, wparam, lparam);
    }
}

LRESULT CALLBACK FileBrowser::Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NCCREATE)
    {
        FileBrowser *created = (FileBrowser *)((const CREATESTRUCTW *)lparam)->lpCreateParams;
        created->m_window = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)created);
    }
    FileBrowser *browser = (FileBrowser *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (browser == nullptr || browser->m_window != window)
    {
        return DefWindowProcW(window, message, wparam, lparam);
    }
    return browser->Handle(message, wparam, lparam);
}

} // namespace fatxgui
