#ifndef FATXGUI_WIN_CONTROLS_HPP_
#define FATXGUI_WIN_CONTROLS_HPP_

// What the windows and dialogs share: Win32 and common controls, with UTF-8
// text, and sizes that follow the monitor's DPI

#include <windows.h>
#include <commctrl.h>

#include <string>

namespace fatxgui
{

extern const wchar_t APP_TITLE[];

std::wstring wide(const std::string &text);

// A size given for 96 DPI, at the window's DPI
int scaled(HWND window, int pixels);

struct ControlSpec
{
    const wchar_t *type; // A window class
    const wchar_t *text;
    DWORD style; // WS_CHILD and WS_VISIBLE are added
    int id;
};

HWND make_control(HWND parent, const ControlSpec &spec);
HWND make_button(HWND parent, const wchar_t *text, int id);
HWND make_label(HWND parent, int id);

void set_text(HWND control, const std::string &text);
std::wstring window_text(HWND control);
void show_control(HWND control, bool visible);
void place(HWND control, const RECT &where);
// Wide enough for its text and a margin, at least the usual button width
int button_width(HWND button);
void center_over_owner(HWND window);
// What Enter does in a window that isn't a dialog
void click_focused_button();

// The message box font (Segoe UI), at a DPI; and a font for every child
class UiFont
{
  public:
    UiFont() = default;
    ~UiFont();
    UiFont(const UiFont &) = delete;
    UiFont &operator=(const UiFont &) = delete;

    void Create(HWND window);
    void ApplyToChildren(HWND window) const;
    HFONT Normal() const
    {
        return m_normal;
    }
    HFONT Bold() const
    {
        return m_bold;
    }

  private:
    void Release();

    HFONT m_normal = nullptr;
    HFONT m_bold = nullptr;
};

// Another window is unusable while this exists, e.g. behind a modal one
class DisabledWhile
{
  public:
    explicit DisabledWhile(HWND window);
    ~DisabledWhile();
    DisabledWhile(const DisabledWhile &) = delete;
    DisabledWhile &operator=(const DisabledWhile &) = delete;

  private:
    const HWND m_window; // Null if there was nothing to disable
};

// A list view in report mode, with Explorer's look
HWND make_list(HWND parent, int id, DWORD style);
void style_list(HWND list);
struct ListColumn
{
    const wchar_t *title;
    int width; // At 96 DPI
    int format; // LVCFMT_LEFT or LVCFMT_RIGHT
};
void add_column(HWND list, const ListColumn &column);
void add_row(HWND list, const std::string &first_cell);
void set_cell(HWND list, int row, int column, const std::string &text);
int selected_row(HWND list);
void select_row(HWND list, int row);

} // namespace fatxgui

#endif // FATXGUI_WIN_CONTROLS_HPP_
