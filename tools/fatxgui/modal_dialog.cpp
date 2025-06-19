#define NOMINMAX
#include "modal_dialog.hpp"

#include "win_controls.hpp"

namespace fatxgui
{

INT_PTR ModalDialog::Show(HWND owner, int resource)
{
    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(resource), owner, Procedure, (LPARAM)this);
}

void ModalDialog::OnNotify(const NMHDR &)
{
}

HBRUSH ModalDialog::OnStaticColor(HWND, HDC)
{
    return nullptr;
}

void ModalDialog::OnResize(int, int)
{
}

INT_PTR CALLBACK ModalDialog::Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_INITDIALOG)
    {
        ModalDialog *dialog = (ModalDialog *)lparam;
        SetWindowLongPtrW(window, DWLP_USER, lparam);
        dialog->m_window = window;
        dialog->OnInit();
        center_over_owner(window);
        return TRUE;
    }
    ModalDialog *dialog = (ModalDialog *)GetWindowLongPtrW(window, DWLP_USER);
    return dialog != nullptr ? dialog->Handle(message, wparam, lparam) : FALSE;
}

INT_PTR ModalDialog::Handle(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_COMMAND)
    {
        if (LOWORD(wparam) == IDCANCEL)
        {
            Close(IDCANCEL);
        }
        else
        {
            OnCommand(LOWORD(wparam), HIWORD(wparam));
        }
        return TRUE;
    }
    if (message == WM_NOTIFY)
    {
        OnNotify(*(const NMHDR *)lparam);
        return TRUE;
    }
    if (message == WM_SIZE)
    {
        OnResize(LOWORD(lparam), HIWORD(lparam));
        return TRUE;
    }
    if (message == WM_CTLCOLORSTATIC)
    {
        return (INT_PTR)OnStaticColor((HWND)lparam, (HDC)wparam);
    }
    return FALSE;
}

} // namespace fatxgui
