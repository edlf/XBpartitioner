#ifndef FATXGUI_XBOX_LAYOUTS_HPP_
#define FATXGUI_XBOX_LAYOUTS_HPP_

#ifdef _WIN32
#include <windows.h>
#endif

namespace fatxgui
{

// The Xbox hard drive layouts' names, in XboxHddLayout's order
const char *const XBOX_LAYOUT_NAMES[] = {"Stock (E, C, X, Y, Z)", "Stock + F (the rest of the drive)", "Stock + F and G (the rest split)"};

#ifdef _WIN32
// The Xbox hard drive layouts in a combo box
inline void fill_layout_combo(HWND combo, int selected)
{
    const wchar_t *const layouts[] = {L"Stock (E, C, X, Y, Z)", L"Stock + F (the rest of the drive)", L"Stock + F and G (the rest split)"};
    for (const wchar_t *layout : layouts)
    {
        SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)layout);
    }
    SendMessageW(combo, CB_SETCURSEL, selected, 0);
}
#endif

} // namespace fatxgui

#endif // FATXGUI_XBOX_LAYOUTS_HPP_
