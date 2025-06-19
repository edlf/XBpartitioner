#define NOMINMAX
#include "win_controls.hpp"

#include <uxtheme.h>

#include <algorithm>
#include <vector>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "uxtheme.lib")
// Version 6 of the common controls: the current Windows look
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' "                          \
                        "processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace fatxgui
{

namespace
{

const int BUTTON_MIN_WIDTH = 80;
const int BUTTON_MARGIN = 24;

BOOL CALLBACK set_child_font(HWND child, LPARAM font)
{
    SendMessageW(child, WM_SETFONT, (WPARAM)font, TRUE);
    return TRUE;
}

SIZE text_size(HWND window, HFONT font, const std::wstring &text)
{
    const HDC dc = GetDC(window);
    const HGDIOBJ previous = SelectObject(dc, font);
    SIZE size = {};
    GetTextExtentPoint32W(dc, text.c_str(), (int)text.size(), &size);
    SelectObject(dc, previous);
    ReleaseDC(window, dc);
    return size;
}

} // namespace

const wchar_t APP_TITLE[] = L"XBpartitioner FATX tools";

std::wstring wide(const std::string &text)
{
    if (text.empty())
    {
        return std::wstring();
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0);
    std::wstring out(length, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), (int)text.size(), &out[0], length);
    return out;
}

int scaled(HWND window, int pixels)
{
    return MulDiv(pixels, (int)GetDpiForWindow(window), USER_DEFAULT_SCREEN_DPI);
}

HWND make_control(HWND parent, const ControlSpec &spec)
{
    return CreateWindowExW(0,
                           spec.type,
                           spec.text,
                           WS_CHILD | WS_VISIBLE | spec.style,
                           0,
                           0,
                           0,
                           0,
                           parent,
                           (HMENU)(INT_PTR)spec.id,
                           GetModuleHandleW(nullptr),
                           nullptr);
}

HWND make_button(HWND parent, const wchar_t *text, int id)
{
    return make_control(parent, ControlSpec{WC_BUTTONW, text, WS_TABSTOP | BS_PUSHBUTTON, id});
}

HWND make_label(HWND parent, int id)
{
    return make_control(parent, ControlSpec{WC_STATICW, L"", SS_NOPREFIX, id});
}

void set_text(HWND control, const std::string &text)
{
    const std::wstring next = wide(text);
    if (next != window_text(control)) // Unchanged text would flicker
    {
        SetWindowTextW(control, next.c_str());
    }
}

std::wstring window_text(HWND control)
{
    const int length = GetWindowTextLengthW(control);
    std::vector<wchar_t> buffer(length + 1);
    GetWindowTextW(control, buffer.data(), length + 1);
    return buffer.data();
}

void show_control(HWND control, bool visible)
{
    ShowWindow(control, visible ? SW_SHOWNA : SW_HIDE);
}

void place(HWND control, const RECT &where)
{
    SetWindowPos(control, nullptr, where.left, where.top, where.right - where.left, where.bottom - where.top, SWP_NOZORDER | SWP_NOACTIVATE);
}

int button_width(HWND button)
{
    const HFONT font = (HFONT)SendMessageW(button, WM_GETFONT, 0, 0);
    const int needed = text_size(button, font, window_text(button)).cx + scaled(button, BUTTON_MARGIN);
    return std::max(needed, scaled(button, BUTTON_MIN_WIDTH));
}

void center_over_owner(HWND window)
{
    const HWND owner = GetWindow(window, GW_OWNER);
    if (owner == nullptr)
    {
        return;
    }
    RECT outer;
    RECT inner;
    GetWindowRect(owner, &outer);
    GetWindowRect(window, &inner);
    const int x = (outer.left + outer.right - (inner.right - inner.left)) / 2;
    const int y = (outer.top + outer.bottom - (inner.bottom - inner.top)) / 2;
    SetWindowPos(window, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void click_focused_button()
{
    const HWND focused = GetFocus();
    wchar_t type[16] = L"";
    GetClassNameW(focused, type, ARRAYSIZE(type));
    if (_wcsicmp(type, WC_BUTTONW) == 0)
    {
        SendMessageW(focused, BM_CLICK, 0, 0);
    }
}

UiFont::~UiFont()
{
    Release();
}

void UiFont::Create(HWND window)
{
    Release();
    NONCLIENTMETRICSW metrics = {sizeof(metrics)};
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, GetDpiForWindow(window));
    m_normal = CreateFontIndirectW(&metrics.lfMessageFont);
    metrics.lfMessageFont.lfWeight = FW_BOLD;
    m_bold = CreateFontIndirectW(&metrics.lfMessageFont);
}

void UiFont::ApplyToChildren(HWND window) const
{
    EnumChildWindows(window, set_child_font, (LPARAM)m_normal);
}

void UiFont::Release()
{
    if (m_normal != nullptr)
    {
        DeleteObject(m_normal);
        DeleteObject(m_bold);
    }
}

DisabledWhile::DisabledWhile(HWND window) : m_window(window != nullptr && IsWindowEnabled(window) ? window : nullptr)
{
    if (m_window != nullptr)
    {
        EnableWindow(m_window, FALSE);
    }
}

DisabledWhile::~DisabledWhile()
{
    if (m_window != nullptr)
    {
        EnableWindow(m_window, TRUE);
    }
}

HWND make_list(HWND parent, int id, DWORD style)
{
    const HWND list = make_control(parent, ControlSpec{WC_LISTVIEWW, L"", WS_TABSTOP | WS_BORDER | LVS_REPORT | LVS_SHOWSELALWAYS | style, id});
    style_list(list);
    return list;
}

void style_list(HWND list)
{
    SetWindowTheme(list, L"Explorer", nullptr);
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
}

void add_column(HWND list, const ListColumn &column)
{
    LVCOLUMNW info = {};
    info.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
    info.pszText = const_cast<wchar_t *>(column.title);
    info.cx = scaled(list, column.width);
    info.fmt = column.format;
    ListView_InsertColumn(list, Header_GetItemCount(ListView_GetHeader(list)), &info);
}

void add_row(HWND list, const std::string &first_cell)
{
    const std::wstring text = wide(first_cell);
    LVITEMW item = {};
    item.mask = LVIF_TEXT;
    item.iItem = ListView_GetItemCount(list);
    item.pszText = const_cast<wchar_t *>(text.c_str());
    ListView_InsertItem(list, &item);
}

void set_cell(HWND list, int row, int column, const std::string &text)
{
    const std::wstring cell = wide(text);
    ListView_SetItemText(list, row, column, const_cast<wchar_t *>(cell.c_str()));
}

int selected_row(HWND list)
{
    return ListView_GetNextItem(list, -1, LVNI_SELECTED);
}

void select_row(HWND list, int row)
{
    ListView_SetItemState(list, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
}

} // namespace fatxgui
