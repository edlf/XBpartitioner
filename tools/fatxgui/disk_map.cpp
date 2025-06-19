#define NOMINMAX
#include "disk_map.hpp"

#include <commctrl.h>
#include <windowsx.h>

#include <algorithm>

#include "text.hpp"
#include "win_controls.hpp"

namespace fatxgui
{

namespace
{

const wchar_t CLASS_NAME[] = L"fatxgui_disk_map";
const COLORREF STANDARD_COLOR = RGB(70, 110, 160);  // Standard partitions (1-5)
const COLORREF EXTENDED_COLOR = RGB(60, 130, 115);  // Extended partitions (6-14)

COLORREF segment_color(const Part &part, bool selected)
{
    if (selected)
    {
        return GetSysColor(COLOR_HIGHLIGHT);
    }
    return part.index >= 0 && part.index < XBOX_STANDARD_PARTITION_COUNT ? STANDARD_COLOR : EXTENDED_COLOR;
}

void fill(HDC dc, const RECT &where, COLORREF color)
{
    SetDCBrushColor(dc, color);
    FillRect(dc, &where, (HBRUSH)GetStockObject(DC_BRUSH));
}

} // namespace

void DiskMap::Create(HWND parent, int id)
{
    WNDCLASSW type = {};
    type.lpfnWndProc = Procedure;
    type.hInstance = GetModuleHandleW(nullptr);
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.style = CS_HREDRAW | CS_VREDRAW;
    type.lpszClassName = CLASS_NAME;
    RegisterClassW(&type);
    m_window = CreateWindowExW(0, CLASS_NAME, L"", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, parent, (HMENU)(INT_PTR)id, type.hInstance, this);
    m_tooltip = CreateWindowExW(
        0, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, m_window, nullptr, type.hInstance, nullptr);
    SendMessageW(m_tooltip, TTM_SETMAXTIPWIDTH, 0, 1000); // Lets the text have lines
}

void DiskMap::Update()
{
    UpdateTooltips();
    InvalidateRect(m_window, nullptr, FALSE);
}

std::vector<RECT> DiskMap::Segments() const
{
    RECT client;
    GetClientRect(m_window, &client);
    const Source &src = m_workspace.src;
    const double total = (double)(src.bytes / HDD_SECTOR_SIZE);
    std::vector<RECT> segments;
    for (const Part &part : src.parts)
    {
        if (total <= 0)
        {
            break;
        }
        const int left = (int)(part.start / total * client.right);
        int right = (int)((part.start + part.sectors) / total * client.right);
        right = std::min(std::max(right, left + 3), (int)client.right);
        segments.push_back(RECT{left, 2, right - 1, client.bottom - 2});
    }
    return segments;
}

void DiskMap::PaintSegment(HDC dc, const RECT &where, int part) const
{
    const Part &shown = m_workspace.src.parts[part];
    const bool selected = part == m_workspace.selected;
    fill(dc, where, segment_color(shown, selected));

    const std::wstring label = shown.index < 0 ? std::wstring(L"FATX") : std::wstring(1, (wchar_t)partition_letter(shown.index));
    SIZE size;
    GetTextExtentPoint32W(dc, label.c_str(), (int)label.size(), &size);
    if (where.right - where.left > size.cx + scaled(m_window, 6))
    {
        RECT box = where;
        SetTextColor(dc, selected ? GetSysColor(COLOR_HIGHLIGHTTEXT) : RGB(255, 255, 255));
        DrawTextW(dc, label.c_str(), -1, &box, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
}

void DiskMap::Paint()
{
    PAINTSTRUCT paint;
    const HDC dc = BeginPaint(m_window, &paint);
    RECT client;
    GetClientRect(m_window, &client);
    fill(dc, client, GetSysColor(COLOR_BTNSHADOW)); // Free space
    SetBkMode(dc, TRANSPARENT);
    const HGDIOBJ previous = SelectObject(dc, m_font);
    const std::vector<RECT> segments = Segments();
    for (int i = 0; i < (int)segments.size(); i++)
    {
        PaintSegment(dc, segments[i], i);
    }
    SelectObject(dc, previous);
    EndPaint(m_window, &paint);
}

void DiskMap::UpdateTooltips()
{
    TTTOOLINFOW tool = {sizeof(tool)};
    tool.hwnd = m_window;
    for (int i = 0; i < m_tools; i++)
    {
        tool.uId = i;
        SendMessageW(m_tooltip, TTM_DELTOOLW, 0, (LPARAM)&tool);
    }
    const std::vector<RECT> segments = Segments();
    m_tools = (int)segments.size();
    for (int i = 0; i < m_tools; i++)
    {
        const Part &part = m_workspace.src.parts[i];
        std::wstring text = wide(partition_name(part.index) + "\n" + size_text(part.sectors * HDD_SECTOR_SIZE));
        tool.uFlags = TTF_SUBCLASS;
        tool.uId = i;
        tool.rect = segments[i];
        tool.lpszText = &text[0];
        SendMessageW(m_tooltip, TTM_ADDTOOLW, 0, (LPARAM)&tool);
    }
}

void DiskMap::Click(LPARAM position, bool right)
{
    const POINT at = {GET_X_LPARAM(position), GET_Y_LPARAM(position)};
    const std::vector<RECT> segments = Segments();
    for (int i = 0; i < (int)segments.size(); i++)
    {
        if (PtInRect(&segments[i], at))
        {
            SendMessageW(GetParent(m_window), WM_FATXGUI_MAP_CLICK, i, right);
            return;
        }
    }
}

LRESULT DiskMap::Handle(UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message)
    {
    case WM_PAINT:
        Paint();
        return 0;
    case WM_SIZE:
        if (m_tooltip != nullptr)
        {
            UpdateTooltips();
        }
        return 0;
    case WM_LBUTTONUP:
        Click(lparam, false);
        return 0;
    case WM_RBUTTONUP:
        Click(lparam, true);
        return 0;
    default:
        return DefWindowProcW(m_window, message, wparam, lparam);
    }
}

LRESULT CALLBACK DiskMap::Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NCCREATE)
    {
        DiskMap *map = (DiskMap *)((const CREATESTRUCTW *)lparam)->lpCreateParams;
        map->m_window = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)map);
    }
    DiskMap *map = (DiskMap *)GetWindowLongPtrW(window, GWLP_USERDATA);
    return map != nullptr ? map->Handle(message, wparam, lparam) : DefWindowProcW(window, message, wparam, lparam);
}

} // namespace fatxgui
