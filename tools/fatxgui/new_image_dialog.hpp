#ifndef FATXGUI_NEW_IMAGE_DIALOG_HPP_
#define FATXGUI_NEW_IMAGE_DIALOG_HPP_

#include "commands.hpp"
#include "modal_dialog.hpp"

namespace fatxgui
{

// Create image: what kind, the file, then that kind's choices
class NewImageDialog : public ModalDialog
{
  public:
    // What was asked for; only after Show() returned IDOK
    const NewImage &Spec() const
    {
        return m_spec;
    }

  protected:
    void OnInit() override;
    void OnCommand(int id, int code) override;

  private:
    void ShowKind();
    void PickFile();
    void PickFolder();
    void ReadSize();
    void Accept();

    NewImage m_spec;
};

} // namespace fatxgui

#endif // FATXGUI_NEW_IMAGE_DIALOG_HPP_
