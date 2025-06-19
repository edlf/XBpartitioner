#define NOMINMAX
#include "view_dialog.hpp"

#include "resource.h"
#include "win_controls.hpp"

namespace fatxgui
{

ViewDialog::~ViewDialog()
{
    if (m_font != nullptr)
    {
        DeleteObject(m_font);
    }
}

void ViewDialog::OnInit()
{
    set_text(Window(), m_title);
    m_font = CreateFontW(
        -scaled(Window(), 14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
    SendMessageW(Item(IDC_VIEW_TEXT), WM_SETFONT, (WPARAM)m_font, TRUE);
    SetWindowTextW(Item(IDC_VIEW_TEXT), wide(m_text).c_str());
    PostMessageW(Item(IDC_VIEW_TEXT), EM_SETSEL, 0, 0); // The dialog would select it all
}

void ViewDialog::OnCommand(int id, int)
{
    if (id == IDOK)
    {
        Close(IDOK);
    }
}

void ViewDialog::OnResize(int width, int height)
{
    place(Item(IDC_VIEW_TEXT), RECT{0, 0, width, height});
}

} // namespace fatxgui
