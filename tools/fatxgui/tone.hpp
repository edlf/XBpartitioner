#ifndef FATXGUI_TONE_HPP_
#define FATXGUI_TONE_HPP_

// What a text says, shown by its color

#ifdef _WIN32
#include <windows.h>
#endif

namespace fatxgui
{

enum Tone
{
    TONE_TEXT,
    TONE_DIM,
    TONE_GOOD,
    TONE_WARN,
    TONE_ERROR,
    TONE_TITLE
};

#ifdef _WIN32
inline COLORREF tone_color(Tone tone)
{
    switch (tone)
    {
    case TONE_DIM:
        return GetSysColor(COLOR_GRAYTEXT);
    case TONE_GOOD:
        return RGB(16, 124, 16);
    case TONE_WARN:
        return RGB(157, 93, 0);
    case TONE_ERROR:
        return RGB(196, 43, 28);
    default:
        return GetSysColor(COLOR_WINDOWTEXT);
    }
}

// For WM_CTLCOLORSTATIC: colors the text and gives the dialog's background
inline HBRUSH tone_brush(HDC dc, Tone tone)
{
    SetTextColor(dc, tone_color(tone));
    SetBkMode(dc, TRANSPARENT);
    return GetSysColorBrush(COLOR_BTNFACE);
}
#endif

} // namespace fatxgui

#endif // FATXGUI_TONE_HPP_
