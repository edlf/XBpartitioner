#ifndef FATXGUI_RESIZE_DIALOG_HPP_
#define FATXGUI_RESIZE_DIALOG_HPP_

#include <stdint.h>

#include "commands.hpp"
#include "modal_dialog.hpp"

namespace fatxgui
{

// Resize, keeping the data: says whether the typed size can keep it, or
// offers the nearest sizes that do
class ResizeDialog : public ModalDialog
{
  public:
    explicit ResizeDialog(const Part &part) : m_part(part)
    {
    }

    // After Show() returned IDOK
    uint64_t NewSectors() const
    {
        return m_new_sectors;
    }
    FatxResizeKind Kind() const
    {
        return m_kind;
    }

  protected:
    void OnInit() override;
    void OnCommand(int id, int code) override;
    HBRUSH OnStaticColor(HWND control, HDC dc) override;

  private:
    void ReadSize();
    // The verdict, the suggestions and the button follow the size
    void Update();
    void OfferKeepingSizes(bool offer);
    void OfferSize(int button, uint64_t sectors);
    void UseSize(uint64_t sectors);
    bool KeepsData() const;

    const Part m_part;
    uint64_t m_new_sectors = 0;
    uint64_t m_size_below = 0;
    uint64_t m_size_above = 0;
    FatxResizeKind m_kind = FATX_RESIZE_KIND_IN_PLACE;
    bool m_ready = false; // The controls are filled
};

} // namespace fatxgui

#endif // FATXGUI_RESIZE_DIALOG_HPP_
