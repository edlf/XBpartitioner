#ifndef FATXGUI_LOG_VIEW_HPP_
#define FATXGUI_LOG_VIEW_HPP_

// The activity log in a read only rich edit: colored lines that can be
// selected and copied, with a right-click menu

#include <windows.h>

#include "activity_log.hpp"

namespace fatxgui
{

class LogView
{
  public:
    LogView() = default;
    LogView(const LogView &) = delete;
    LogView &operator=(const LogView &) = delete;

    void Create(HWND parent, int id);
    HWND Window() const
    {
        return m_edit;
    }
    // Appends the lines added since, and scrolls to the end
    void Update(const ActivityLog &log);
    // From the parent's WM_NOTIFY (EN_MSGFILTER): a right-click opens the menu
    void OnFilteredMessage(LPARAM notification);
    // ID_LOG_*, from the menu
    void OnCommand(int id);

  private:
    void Append(const LogLine &line);
    void ShowMenu();
    void CopyAll();

    HWND m_edit = nullptr;
    size_t m_shown = 0; // Lines appended so far
};

} // namespace fatxgui

#endif // FATXGUI_LOG_VIEW_HPP_
