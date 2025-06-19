#define NOMINMAX
#include "progress_window.hpp"

#include <commctrl.h>

#include "resource.h"
#include "text.hpp"
#include "tone.hpp"
#include "win_controls.hpp"

namespace fatxgui
{

namespace
{

const int BAR_STEPS = 100;

} // namespace

ProgressWindow::~ProgressWindow()
{
    Hide();
    if (m_taskbar != nullptr)
    {
        m_taskbar->Release();
    }
}

void ProgressWindow::Create(HWND owner)
{
    m_owner = owner;
    m_marquee = false;
    m_copy_started = 0;
    m_window = CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_PROGRESS), owner, Procedure, 0);
    SendMessageW(Item(IDC_PROGRESS_BAR), PBM_SETRANGE32, 0, BAR_STEPS);
    if (m_taskbar == nullptr)
    {
        CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m_taskbar));
    }
    EnableWindow(owner, FALSE);
    center_over_owner(m_window);
    ShowWindow(m_window, SW_SHOW);
}

void ProgressWindow::Show(HWND owner, const JobStatus &status)
{
    if (m_window == nullptr)
    {
        Create(owner);
    }
    if (window_text(m_window) != wide(status.title)) // The next job of a chain
    {
        m_copy_started = 0;
        set_text(m_window, status.title);
    }
    set_text(Item(IDC_STAGE), status.cancelling ? std::string("Cancelling...") : status.stage);
    std::string warning;
    if (status.writes)
    {
        warning = status.close_refused ? "Writing: wait until this is done before closing." : "Writing: don't switch off or unplug anything.";
    }
    set_text(Item(IDC_WARNING), warning);
    show_control(Item(IDCANCEL), status.cancellable);
    EnableWindow(Item(IDCANCEL), !status.cancelling);
    SetTransfer(status);
    SetPercent(status.percent);
    SetTaskbar(status.percent);
}

void ProgressWindow::SetTransfer(const JobStatus &status)
{
    if (status.total_bytes == 0)
    {
        m_copy_started = 0;
        set_text(Item(IDC_TRANSFER), std::string());
        return;
    }
    if (m_copy_started == 0)
    {
        m_copy_started = GetTickCount64();
    }
    const double seconds = (double)(GetTickCount64() - m_copy_started) / 1000.0;
    set_text(Item(IDC_TRANSFER), transfer_text(status.done_bytes, status.total_bytes, seconds));
}

void ProgressWindow::SetTaskbar(int percent)
{
    if (m_taskbar == nullptr)
    {
        return;
    }
    m_taskbar->SetProgressState(m_owner, percent < 0 ? TBPF_INDETERMINATE : TBPF_NORMAL);
    if (percent >= 0)
    {
        m_taskbar->SetProgressValue(m_owner, percent, BAR_STEPS);
    }
}

void ProgressWindow::Hide()
{
    if (m_window == nullptr)
    {
        return;
    }
    if (m_taskbar != nullptr)
    {
        m_taskbar->SetProgressState(m_owner, TBPF_NOPROGRESS);
    }
    EnableWindow(m_owner, TRUE); // Before destroying, so the focus goes back to it
    DestroyWindow(m_window);
    m_window = nullptr;
}

// A marquee until the work reports how far it is
void ProgressWindow::SetPercent(int percent)
{
    const HWND bar = Item(IDC_PROGRESS_BAR);
    const bool marquee = percent < 0;
    if (marquee != m_marquee)
    {
        m_marquee = marquee;
        const LONG_PTR style = GetWindowLongPtrW(bar, GWL_STYLE);
        SetWindowLongPtrW(bar, GWL_STYLE, marquee ? style | PBS_MARQUEE : style & ~PBS_MARQUEE);
        SendMessageW(bar, PBM_SETMARQUEE, marquee, 0);
    }
    if (!marquee && SendMessageW(bar, PBM_GETPOS, 0, 0) != percent)
    {
        // Windows animates a bar going up, which lags behind; going back down
        // is immediate
        SendMessageW(bar, PBM_SETPOS, percent + 1, 0);
        SendMessageW(bar, PBM_SETPOS, percent, 0);
    }
}

HWND ProgressWindow::Item(int id) const
{
    return GetDlgItem(m_window, id);
}

INT_PTR CALLBACK ProgressWindow::Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message)
    {
    case WM_INITDIALOG:
        return TRUE;
    case WM_CLOSE:
        PostMessageW(GetWindow(window, GW_OWNER), WM_CLOSE, 0, 0);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wparam) == IDCANCEL)
        {
            PostMessageW(GetWindow(window, GW_OWNER), WM_COMMAND, CANCEL_COMMAND, 0);
        }
        return TRUE;
    case WM_CTLCOLORSTATIC:
        if (GetDlgCtrlID((HWND)lparam) == IDC_WARNING)
        {
            return (INT_PTR)tone_brush((HDC)wparam, TONE_WARN);
        }
        return FALSE;
    default:
        return FALSE;
    }
}

} // namespace fatxgui
