#define NOMINMAX
#include "name_dialog.hpp"

#include "resource.h"
#include "text.hpp"
#include "win_controls.hpp"

namespace fatxgui
{

void NameDialog::OnInit()
{
    set_text(Window(), m_rule.Title());
    set_text(Item(IDC_NAME_LABEL), m_rule.Label());
    set_text(Item(IDOK), m_rule.ButtonText());
    SendMessageW(Item(IDC_NAME), EM_LIMITTEXT, m_rule.MaxLength(), 0);
    const std::string initial = m_name; // Setting the text reads it back
    set_text(Item(IDC_NAME), initial);
    Update();
}

void NameDialog::Update()
{
    m_name = utf8(window_text(Item(IDC_NAME)));
    const std::string problem = m_rule.Problem(m_name);
    set_text(Item(IDC_PROBLEM), m_name.empty() ? std::string() : problem); // Nothing typed yet: no complaint
    EnableWindow(Item(IDOK), problem.empty());
}

void NameDialog::OnCommand(int id, int code)
{
    if (id == IDC_NAME && code == EN_CHANGE)
    {
        Update();
    }
    else if (id == IDOK && m_rule.Problem(m_name).empty())
    {
        Close(IDOK);
    }
}

} // namespace fatxgui
