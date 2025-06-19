#ifndef FATXGUI_VIEW_DIALOG_HPP_
#define FATXGUI_VIEW_DIALOG_HPP_

// The F3 viewer: a file's start, read only, in a fixed width font

#include <windows.h>

#include <string>

#include "modal_dialog.hpp"

namespace fatxgui
{

class ViewDialog : public ModalDialog
{
  public:
    ViewDialog(const std::string &title, const std::string &text) : m_title(title), m_text(text)
    {
    }
    ~ViewDialog() override;

  protected:
    void OnInit() override;
    void OnCommand(int id, int code) override;
    void OnResize(int width, int height) override;

  private:
    const std::string m_title;
    const std::string m_text;
    HFONT m_font = nullptr;
};

} // namespace fatxgui

#endif // FATXGUI_VIEW_DIALOG_HPP_
