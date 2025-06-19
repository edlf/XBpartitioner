#define NOMINMAX
#include "new_image_dialog.hpp"

#include <algorithm>

#include "drive_survey.hpp"
#include "resource.h"
#include "text.hpp"
#include "win_controls.hpp"
#include "windows_shell.hpp"
#include "xbox_layouts.hpp"

namespace fatxgui
{

namespace
{

const wchar_t HDD_DESCRIPTION[] = L"A whole hard drive: an Xbox partition table and an empty FATX file system on every partition, "
                                  L"like Format Xbox HDD. The file only takes the space that's written.";
const wchar_t MEMORY_UNIT_DESCRIPTION[] = L"One FATX volume with 16 KB clusters and no partition table, as the Xbox formats a memory unit. "
                                          L"A real memory unit holds 8 MB; USB sticks used as one go up to 4 GB here.";

const double MAX_HDD_GB = 16.0 * 1024.0;

double clamped(double value, double low, double high)
{
    return std::max(low, std::min(value, high));
}

} // namespace

void NewImageDialog::OnInit()
{
    CheckRadioButton(Window(), IDC_KIND_HDD, IDC_KIND_MEMORY_UNIT, IDC_KIND_MEMORY_UNIT);
    fill_layout_combo(Item(IDC_LAYOUT), m_spec.layout);
    CheckDlgButton(Window(), IDC_LBA48_V4, m_spec.lba48_v4 ? BST_CHECKED : BST_UNCHECKED);
    set_text(Item(IDC_FROM), "(empty)");
    EnableWindow(Item(IDOK), FALSE); // Until there's a file
    ShowKind();
}

// Each kind has its own size and choices
void NewImageDialog::ShowKind()
{
    const bool hdd = m_spec.kind == NEW_IMAGE_XBOX_HDD;
    SetWindowTextW(Item(IDC_DESCRIPTION), hdd ? HDD_DESCRIPTION : MEMORY_UNIT_DESCRIPTION);
    SetWindowTextW(Item(IDC_SIZE_LABEL), hdd ? L"&Size (GB):" : L"&Size (MB):");
    set_text(Item(IDC_SIZE_EDIT), hdd ? format("%.1f", m_spec.hdd_gb) : format("%.0f", m_spec.mu_mb));
    for (int id : {IDC_LAYOUT_LABEL, IDC_LAYOUT, IDC_LBA48_V4})
    {
        show_control(Item(id), hdd);
    }
    for (int id : {IDC_FROM_LABEL, IDC_FROM, IDC_PICK_FROM, IDC_CLEAR_FROM})
    {
        show_control(Item(id), !hdd);
    }
}

// The size typed, kept within what the kind allows
void NewImageDialog::ReadSize()
{
    const double typed = _wtof(window_text(Item(IDC_SIZE_EDIT)).c_str());
    if (m_spec.kind == NEW_IMAGE_XBOX_HDD)
    {
        const double min_gb = (double)XBOX_HDD_MIN_BYTES / (1024.0 * 1024.0 * 1024.0);
        m_spec.hdd_gb = clamped(typed, min_gb, MAX_HDD_GB);
    }
    else
    {
        m_spec.mu_mb = clamped(typed, 1.0, (double)(FORMAT_MAX_BYTES / (1024 * 1024)));
    }
}

void NewImageDialog::PickFile()
{
    if (pick_file(Window(), true, &m_spec.path))
    {
        SetWindowTextW(Item(IDC_FILE), m_spec.path.c_str());
        EnableWindow(Item(IDOK), TRUE);
    }
}

void NewImageDialog::PickFolder()
{
    if (pick_folder(Window(), &m_spec.from))
    {
        SetWindowTextW(Item(IDC_FROM), m_spec.from.c_str());
    }
}

void NewImageDialog::Accept()
{
    if (m_spec.path.empty())
    {
        return;
    }
    ReadSize();
    m_spec.layout = (int)SendMessageW(Item(IDC_LAYOUT), CB_GETCURSEL, 0, 0);
    m_spec.lba48_v4 = IsDlgButtonChecked(Window(), IDC_LBA48_V4) == BST_CHECKED;
    Close(IDOK);
}

void NewImageDialog::OnCommand(int id, int code)
{
    switch (id)
    {
    case IDC_KIND_HDD:
    case IDC_KIND_MEMORY_UNIT:
        ReadSize();
        m_spec.kind = id == IDC_KIND_HDD ? NEW_IMAGE_XBOX_HDD : NEW_IMAGE_MEMORY_UNIT;
        ShowKind();
        break;
    case IDC_SIZE_EDIT:
        if (code == EN_KILLFOCUS) // Shows the size that will be used
        {
            ReadSize();
            ShowKind();
        }
        break;
    case IDC_PICK_FILE:
        PickFile();
        break;
    case IDC_PICK_FROM:
        PickFolder();
        break;
    case IDC_CLEAR_FROM:
        m_spec.from.clear();
        set_text(Item(IDC_FROM), "(empty)");
        break;
    case IDOK:
        Accept();
        break;
    }
}

} // namespace fatxgui
