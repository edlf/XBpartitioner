#ifndef FATXGUI_BANNER_HPP_
#define FATXGUI_BANNER_HPP_

// The line about unfinished work, and TRIM on drives, with its button

#include <windows.h>

#include "commands.hpp"

namespace fatxgui
{

class Banner
{
  public:
    Banner(Commands &commands, const Workspace &workspace) : m_commands(commands), m_workspace(workspace)
    {
    }
    Banner(const Banner &) = delete;
    Banner &operator=(const Banner &) = delete;

    // The controls are the parent's children
    void Create(HWND parent);
    // False while there's nothing to say: it takes no room then
    bool IsShown() const;
    int Height() const;
    void Place(const RECT &where);
    void Update();
    void Click();
    // For WM_CTLCOLORSTATIC; null if it isn't the banner's warning
    HBRUSH OnStaticColor(HWND control, HDC dc) const;

  private:
    Commands &m_commands;
    const Workspace &m_workspace;
    HWND m_parent = nullptr;
};

} // namespace fatxgui

#endif // FATXGUI_BANNER_HPP_
