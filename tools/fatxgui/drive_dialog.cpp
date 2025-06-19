#define NOMINMAX
#include "drive_dialog.hpp"

#include "resource.h"
#include "text.hpp"
#include "win_controls.hpp"
#include "xbox_layouts.hpp"

namespace fatxgui
{

void DriveDialog::OnInit()
{
    set_text(Window(), m_choice.Title());
    set_text(Item(IDC_INTRO), m_choice.Intro());
    set_text(Item(IDOK), m_choice.ButtonText());
    ShowLayoutOptions();
    FillList();
    Update();
}

void DriveDialog::ShowLayoutOptions()
{
    const bool asks = m_choice.AsksLayout();
    show_control(Item(IDC_LAYOUT_LABEL), asks);
    show_control(Item(IDC_LAYOUT), asks);
    show_control(Item(IDC_LBA48_V4), asks);
    fill_layout_combo(Item(IDC_LAYOUT), XBOX_HDD_F);
    CheckDlgButton(Window(), IDC_LBA48_V4, BST_CHECKED);
}

void DriveDialog::FillList()
{
    const HWND list = Item(IDC_DRIVE_LIST);
    style_list(list);
    add_column(list, ListColumn{L"Drive", 100, LVCFMT_LEFT});
    add_column(list, ListColumn{L"Model", 170, LVCFMT_LEFT});
    add_column(list, ListColumn{L"Size", 75, LVCFMT_RIGHT});
    add_column(list, ListColumn{L"Contents", 200, LVCFMT_LEFT});
    for (const DriveInfo &drive : m_drives)
    {
        if (!m_choice.Lists(drive))
        {
            continue;
        }
        const int row = (int)m_shown.size();
        m_shown.push_back(drive);
        add_row(list, drive_name(drive.number));
        set_cell(list, row, 1, drive.model);
        set_cell(list, row, 2, size_text(drive.bytes));
        set_cell(list, row, 3, m_choice.Holds(drive));
    }
}

bool DriveDialog::CanPick(int row) const
{
    return row >= 0 && row < (int)m_shown.size() && m_choice.Refusal(m_shown[row]).empty();
}

void DriveDialog::Update()
{
    const int row = selected_row(Item(IDC_DRIVE_LIST));
    std::string reason;
    if (m_shown.empty())
    {
        reason = "None found.";
    }
    else if (row >= 0)
    {
        reason = m_choice.Refusal(m_shown[row]);
    }
    set_text(Item(IDC_REASON), reason);
    EnableWindow(Item(IDOK), CanPick(row));
}

void DriveDialog::Accept()
{
    const int row = selected_row(Item(IDC_DRIVE_LIST));
    if (!CanPick(row))
    {
        return;
    }
    m_picked = row;
    m_choice.SetLayout((int)SendMessageW(Item(IDC_LAYOUT), CB_GETCURSEL, 0, 0), IsDlgButtonChecked(Window(), IDC_LBA48_V4) == BST_CHECKED);
    Close(IDOK);
}

void DriveDialog::OnCommand(int id, int)
{
    if (id == IDOK)
    {
        Accept();
    }
    else if (id == IDC_LOOK_AGAIN)
    {
        Close(LOOK_AGAIN);
    }
}

void DriveDialog::OnNotify(const NMHDR &header)
{
    if (header.idFrom != IDC_DRIVE_LIST)
    {
        return;
    }
    if (header.code == LVN_ITEMCHANGED)
    {
        Update();
    }
    else if (header.code == NM_DBLCLK)
    {
        Accept();
    }
}

} // namespace fatxgui
