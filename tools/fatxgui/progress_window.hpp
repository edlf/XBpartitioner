#ifndef FATXGUI_PROGRESS_WINDOW_HPP_
#define FATXGUI_PROGRESS_WINDOW_HPP_

// The running job's progress, also on the taskbar button: what's being done,
// how much is copied, how fast and how long is left, and Cancel for the work
// that can stop. The window behind it is disabled meanwhile, and closing this
// one asks that window to close.

#include <windows.h>
#include <shobjidl.h>

#include "job_runner.hpp"

namespace fatxgui
{

class ProgressWindow
{
  public:
    // Sent to the owner (WM_COMMAND) by the Cancel button and Esc
    static const int CANCEL_COMMAND = 2000;

    ProgressWindow() = default;
    ~ProgressWindow();
    ProgressWindow(const ProgressWindow &) = delete;
    ProgressWindow &operator=(const ProgressWindow &) = delete;

    // Shows it over owner if it isn't up yet
    void Show(HWND owner, const JobStatus &status);
    HWND Window() const
    {
        return m_window;
    }
    void Hide();
    bool IsShown() const
    {
        return m_window != nullptr;
    }

  private:
    static INT_PTR CALLBACK Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    void Create(HWND owner);
    void SetPercent(int percent);
    void SetTransfer(const JobStatus &status);
    void SetTaskbar(int percent);
    HWND Item(int id) const;

    HWND m_window = nullptr;
    HWND m_owner = nullptr;
    ITaskbarList3 *m_taskbar = nullptr; // Null if there's no taskbar to tell
    bool m_marquee = false;
    ULONGLONG m_copy_started = 0; // 0 until the work copies
};

} // namespace fatxgui

#endif // FATXGUI_PROGRESS_WINDOW_HPP_
