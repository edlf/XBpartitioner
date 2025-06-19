#ifndef FATXGUI_NAME_DIALOG_HPP_
#define FATXGUI_NAME_DIALOG_HPP_

#include <string>

#include "modal_dialog.hpp"
#include "name_rules.hpp"

namespace fatxgui
{

class NameDialog : public ModalDialog
{
  public:
    NameDialog(const NameRule &rule, const std::string &initial) : m_rule(rule), m_name(initial)
    {
    }

    // After Show() returned IDOK
    const std::string &Name() const
    {
        return m_name;
    }

  protected:
    void OnInit() override;
    void OnCommand(int id, int code) override;

  private:
    void Update();

    const NameRule &m_rule;
    std::string m_name;
};

} // namespace fatxgui

#endif // FATXGUI_NAME_DIALOG_HPP_
