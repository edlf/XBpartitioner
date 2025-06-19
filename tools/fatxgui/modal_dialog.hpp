#ifndef FATXGUI_MODAL_DIALOG_HPP_
#define FATXGUI_MODAL_DIALOG_HPP_

#include <windows.h>

namespace fatxgui
{

// A modal dialog from a resource template, centered over its owner
class ModalDialog
{
  public:
    ModalDialog() = default;
    virtual ~ModalDialog() = default;
    ModalDialog(const ModalDialog &) = delete;
    ModalDialog &operator=(const ModalDialog &) = delete;

    // The id it was closed with: IDOK, IDCANCEL or the dialog's own
    INT_PTR Show(HWND owner, int resource);

  protected:
    virtual void OnInit() = 0;
    // A control's notification; IDCANCEL already closes the dialog
    virtual void OnCommand(int id, int code) = 0;
    // A list view's or another common control's notification
    virtual void OnNotify(const NMHDR &header);
    // The brush behind a static whose colors were set on dc; null for the usual
    virtual HBRUSH OnStaticColor(HWND control, HDC dc);
    // For a dialog with a sizing border: its client area's new size
    virtual void OnResize(int width, int height);

    HWND Window() const
    {
        return m_window;
    }
    HWND Item(int id) const
    {
        return GetDlgItem(m_window, id);
    }
    void Close(INT_PTR result)
    {
        EndDialog(m_window, result);
    }

  private:
    static INT_PTR CALLBACK Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    INT_PTR Handle(UINT message, WPARAM wparam, LPARAM lparam);

    HWND m_window = nullptr;
};

} // namespace fatxgui

#endif // FATXGUI_MODAL_DIALOG_HPP_
