#define NOMINMAX
#include "log_view.hpp"

#include <richedit.h>

#include "resource.h"
#include "win_controls.hpp"

namespace fatxgui
{

namespace
{

const LPARAM TEXT_LIMIT = 16 * 1024 * 1024;

} // namespace

void LogView::Create(HWND parent, int id)
{
    LoadLibraryW(L"Msftedit.dll"); // Registers the rich edit class
    const DWORD style = WS_TABSTOP | WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_NOHIDESEL;
    m_edit = make_control(parent, ControlSpec{MSFTEDIT_CLASS, L"", style, id});
    SendMessageW(m_edit, EM_EXLIMITTEXT, 0, TEXT_LIMIT);
    SendMessageW(m_edit, EM_SETEVENTMASK, 0, ENM_MOUSEEVENTS);
}

void LogView::Update(const ActivityLog &log)
{
    const std::vector<LogLine> lines = log.LinesFrom(m_shown);
    if (lines.empty())
    {
        return;
    }
    for (const LogLine &line : lines)
    {
        Append(line);
    }
    m_shown += lines.size();
    SendMessageW(m_edit, WM_VSCROLL, SB_BOTTOM, 0);
}

void LogView::Append(const LogLine &line)
{
    const CHARRANGE end = {LONG_MAX, LONG_MAX};
    SendMessageW(m_edit, EM_EXSETSEL, 0, (LPARAM)&end);

    CHARFORMAT2W format = {};
    format.cbSize = sizeof(format);
    format.dwMask = CFM_COLOR | CFM_BOLD;
    format.crTextColor = tone_color(line.tone);
    format.dwEffects = line.tone == TONE_TITLE ? CFE_BOLD : 0;
    SendMessageW(m_edit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&format);

    const std::wstring text = (m_shown == 0 && GetWindowTextLengthW(m_edit) == 0 ? L"" : L"\r\n") + wide(line.text);
    SendMessageW(m_edit, EM_REPLACESEL, FALSE, (LPARAM)text.c_str());
}

void LogView::OnFilteredMessage(LPARAM notification)
{
    if (((const MSGFILTER *)notification)->msg == WM_RBUTTONUP)
    {
        ShowMenu();
    }
}

void LogView::ShowMenu()
{
    CHARRANGE selection;
    SendMessageW(m_edit, EM_EXGETSEL, 0, (LPARAM)&selection);
    const HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, selection.cpMin == selection.cpMax ? MF_GRAYED : MF_STRING, ID_LOG_COPY, L"Copy\tCtrl+C");
    AppendMenuW(menu, MF_STRING, ID_LOG_COPY_ALL, L"Copy the whole log");
    AppendMenuW(menu, MF_STRING, ID_LOG_SELECT_ALL, L"Select all\tCtrl+A");
    POINT at;
    GetCursorPos(&at);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, at.x, at.y, 0, GetParent(m_edit), nullptr);
    DestroyMenu(menu);
}

void LogView::OnCommand(int id)
{
    if (id == ID_LOG_COPY)
    {
        SendMessageW(m_edit, WM_COPY, 0, 0);
    }
    else if (id == ID_LOG_COPY_ALL)
    {
        CopyAll();
    }
    else if (id == ID_LOG_SELECT_ALL)
    {
        SetFocus(m_edit);
        SendMessageW(m_edit, EM_SETSEL, 0, -1);
    }
}

// What was selected stays selected
void LogView::CopyAll()
{
    CHARRANGE selection;
    SendMessageW(m_edit, EM_EXGETSEL, 0, (LPARAM)&selection);
    SendMessageW(m_edit, EM_SETSEL, 0, -1);
    SendMessageW(m_edit, WM_COPY, 0, 0);
    SendMessageW(m_edit, EM_EXSETSEL, 0, (LPARAM)&selection);
}

} // namespace fatxgui
