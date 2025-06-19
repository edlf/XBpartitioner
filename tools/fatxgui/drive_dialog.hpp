#ifndef FATXGUI_DRIVE_DIALOG_HPP_
#define FATXGUI_DRIVE_DIALOG_HPP_

// Picking a drive: to open it, or to format it as FATX or as an Xbox hard drive

#include <string>
#include <vector>

#include "commands.hpp"
#include "drive_choice.hpp"
#include "modal_dialog.hpp"

namespace fatxgui
{

class DriveDialog : public ModalDialog
{
  public:
    // Closed with: look for the drives again, then show it again
    static const INT_PTR LOOK_AGAIN = 100;

    DriveDialog(DriveChoice &choice, const std::vector<DriveInfo> &drives) : m_choice(choice), m_drives(drives)
    {
    }

    // The drive picked; only after Show() returned IDOK
    const DriveInfo &Picked() const
    {
        return m_shown[m_picked];
    }

  protected:
    void OnInit() override;
    void OnCommand(int id, int code) override;
    void OnNotify(const NMHDR &header) override;

  private:
    void FillList();
    void ShowLayoutOptions();
    // The pick button and the reason follow the selected drive
    void Update();
    void Accept();
    bool CanPick(int row) const;

    DriveChoice &m_choice;
    const std::vector<DriveInfo> m_drives;
    std::vector<DriveInfo> m_shown; // Alongside the list
    int m_picked = 0;
};

} // namespace fatxgui

#endif // FATXGUI_DRIVE_DIALOG_HPP_
