// The selected partition: what it is, and what can be done to it

#define NOMINMAX
#include "selected_panel.hpp"

#include <commctrl.h>

#include "resource.h"
#include "text.hpp"

namespace fatxgui
{

namespace
{

const uint32_t CLUSTER_KB[] = {16, 32, 64, 128, 256, 512, 1024};
const int USAGE_STEPS = 1000;

struct ActionButton
{
    int id;
    const wchar_t *text;
};
const ActionButton ACTION_BUTTONS[] = {{ID_PART_CHECK, L"Check"},
                                       {ID_PART_BROWSE, L"Browse files"},
                                       {ID_PART_REPAIR, L"Repair..."},
                                       {ID_PART_RESIZE, L"Resize..."},
                                       {ID_PART_DEFRAGMENT, L"Defragment..."},
                                       {ID_PART_FINISH_RESIZE, L"Finish resize"}};

std::string interrupted_text(const Part &part, bool can_finish)
{
    std::string text = "A resize or cluster size change was interrupted.";
    if (part.resize_new != 0)
    {
        text = "A resize from " + megabytes_text(part.resize_old) + " to " + megabytes_text(part.resize_new) + " was interrupted.";
    }
    return text + (can_finish ? " It can't be used until it's finished."
                              : " Finish it with the tool that started it: this drive has no partition table.");
}

} // namespace

void SelectedPanel::Create(HWND parent)
{
    m_parent = parent;
    make_label(parent, IDC_SUMMARY_TITLE);
    make_label(parent, IDC_SUMMARY);
    const HWND usage = make_control(parent, ControlSpec{PROGRESS_CLASSW, L"", 0, IDC_USAGE});
    SendMessageW(usage, PBM_SETRANGE32, 0, USAGE_STEPS);
    make_label(parent, IDC_STATUS);
    for (const ActionButton &button : ACTION_BUTTONS)
    {
        make_button(parent, button.text, button.id);
    }
    SetWindowTextW(make_label(parent, IDC_CLUSTER_LABEL), L"Cluster size:");
    const HWND combo = make_control(parent, ControlSpec{WC_COMBOBOXW, L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, IDC_CLUSTER_SIZE});
    for (uint32_t size : CLUSTER_KB)
    {
        SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)wide(format("%u KB", size)).c_str());
    }
    SendMessageW(combo, CB_SETCURSEL, 0, 0);
    make_button(parent, L"Change...", IDC_CLUSTER_CHANGE);
}

void SelectedPanel::SetFont(const UiFont &font) const
{
    SendMessageW(Item(IDC_SUMMARY_TITLE), WM_SETFONT, (WPARAM)font.Bold(), TRUE);
}

int SelectedPanel::Height() const
{
    return scaled(m_parent, 140);
}

// Title, usage bar and summary, the status, the buttons, the cluster size
void SelectedPanel::Place(const RECT &where)
{
    const int gap = scaled(m_parent, 6);
    const int line = scaled(m_parent, 20);
    const int button = scaled(m_parent, 26);
    const int usage_left = where.left + scaled(m_parent, 150);
    const int usage_right = usage_left + scaled(m_parent, 220);
    int top = where.top;

    place(Item(IDC_SUMMARY_TITLE), RECT{where.left, top, usage_left, top + line});
    place(Item(IDC_USAGE), RECT{usage_left, top + 2, usage_right, top + line - 2});
    place(Item(IDC_SUMMARY), RECT{usage_right + gap * 2, top, where.right, top + line});
    top += line + gap;
    place(Item(IDC_STATUS), RECT{where.left, top, where.right, top + line * 2});
    top += line * 2 + gap;
    PlaceButtons(RECT{where.left, top, where.right, top + button});
    top += button + gap;

    const int combo_left = where.left + scaled(m_parent, 80);
    const int combo_right = combo_left + scaled(m_parent, 100);
    place(Item(IDC_CLUSTER_LABEL), RECT{where.left, top + gap, combo_left, top + button});
    place(Item(IDC_CLUSTER_SIZE), RECT{combo_left, top + 1, combo_right, top + scaled(m_parent, 220)});
    place(Item(IDC_CLUSTER_CHANGE), RECT{combo_right + gap, top, combo_right + gap + button_width(Item(IDC_CLUSTER_CHANGE)), top + button});
}

void SelectedPanel::PlaceButtons(const RECT &row) const
{
    int x = row.left;
    for (const ActionButton &button : ACTION_BUTTONS)
    {
        const int width = button_width(Item(button.id));
        place(Item(button.id), RECT{x, row.top, x + width, row.bottom});
        x += width + scaled(m_parent, 6);
    }
}

std::string SelectedPanel::Summary(const Part &part) const
{
    std::string text = size_text(part.sectors * HDD_SECTOR_SIZE) + " at " + size_text(part.start * HDD_SECTOR_SIZE);
    if (part.usage_ok)
    {
        text = size_text(part.usage.used_clusters * part.usage.cluster_bytes) + " used of " + text +
               format(", %u KB clusters", part.usage.cluster_bytes / 1024);
    }
    return text;
}

SelectedPanel::Status SelectedPanel::StatusOf(const Part &part) const
{
    const Source &src = m_workspace.src;
    if (!part.fits)
    {
        return {std::string("It ends past the end of the ") + (src.type == Source::DRIVE ? "drive." : "image."), TONE_ERROR};
    }
    if (part.resizing)
    {
        return {interrupted_text(part, src.CanResize()), TONE_ERROR};
    }
    if (!part.fatx || !part.usage_ok)
    {
        return {"Resizing and cluster size changes need a FATX file system.", TONE_DIM};
    }
    if (!src.CanResize())
    {
        return {src.stock_layout ? "Can't be resized: the stock partitions have fixed places, and there's no partition table to hold a new size."
                                 : "Can't be resized: the FATX volume fills the drive, and there's no partition table to hold a new size.",
                TONE_DIM};
    }
    if (!src.CanRecluster())
    {
        return {"Changing the cluster size and defragmenting need an image of the drive: the new file system is built as a full copy first.",
                TONE_DIM};
    }
    return {"Resizing and cluster size changes keep the data. Check shows how fragmented the partition is.", TONE_DIM};
}

void SelectedPanel::ShowControls(bool visible) const
{
    for (int id : {IDC_SUMMARY_TITLE, IDC_SUMMARY, IDC_USAGE, IDC_STATUS, IDC_CLUSTER_LABEL, IDC_CLUSTER_SIZE, IDC_CLUSTER_CHANGE})
    {
        show_control(Item(id), visible);
    }
    for (const ActionButton &button : ACTION_BUTTONS)
    {
        show_control(Item(button.id), visible);
    }
}

void SelectedPanel::ShowUsage(const Part &part) const
{
    show_control(Item(IDC_USAGE), part.usage_ok);
    const uint64_t total = part.sectors * HDD_SECTOR_SIZE;
    if (part.usage_ok && total != 0)
    {
        const double used = (double)(part.usage.used_clusters * part.usage.cluster_bytes);
        SendMessageW(Item(IDC_USAGE), PBM_SETPOS, (WPARAM)(used / (double)total * USAGE_STEPS), 0);
    }
}

void SelectedPanel::Update()
{
    const Part *part = m_actions.Selected();
    ShowControls(part != nullptr);
    if (part == nullptr)
    {
        return;
    }
    set_text(Item(IDC_SUMMARY_TITLE), partition_name(part->index));
    set_text(Item(IDC_SUMMARY), Summary(*part));
    ShowUsage(*part);

    const Status status = StatusOf(*part);
    m_status_tone = status.tone;
    set_text(Item(IDC_STATUS), status.text);
    InvalidateRect(Item(IDC_STATUS), nullptr, TRUE);

    for (const ActionButton &button : ACTION_BUTTONS)
    {
        EnableWindow(Item(button.id), m_actions.IsEnabled(button.id));
    }
    show_control(Item(ID_PART_FINISH_RESIZE), part->resizing);
    EnableWindow(Item(IDC_CLUSTER_SIZE), m_actions.IsEnabled(ID_PART_DEFRAGMENT));
    UpdateClusterButton();
}

uint32_t SelectedPanel::ChosenClusterBytes() const
{
    const LRESULT chosen = SendMessageW(Item(IDC_CLUSTER_SIZE), CB_GETCURSEL, 0, 0);
    return CLUSTER_KB[chosen < 0 ? 0 : chosen] * 1024;
}

// The size it has already can't be changed to: Defragment rebuilds at it
void SelectedPanel::UpdateClusterButton()
{
    const Part *part = m_actions.Selected();
    const bool can = part != nullptr && m_actions.IsEnabled(ID_PART_DEFRAGMENT) && ChosenClusterBytes() != part->usage.cluster_bytes;
    EnableWindow(Item(IDC_CLUSTER_CHANGE), can);
}

void SelectedPanel::ChangeClusterSize()
{
    m_actions.Recluster(ChosenClusterBytes());
}

HBRUSH SelectedPanel::OnStaticColor(HWND control, HDC dc) const
{
    return control == Item(IDC_STATUS) ? tone_brush(dc, m_status_tone) : nullptr;
}

} // namespace fatxgui
