#define NOMINMAX
#include "partition_list.hpp"

#include <algorithm>

#include "text.hpp"
#include "tone.hpp"
#include "win_controls.hpp"

namespace fatxgui
{

namespace
{

const int STATE_COLUMN = 3;

std::string part_state(const Part &part)
{
    if (!part.fits)
    {
        return "past the end";
    }
    if (part.resizing)
    {
        return "interrupted resize";
    }
    if (!part.fatx)
    {
        return "not FATX";
    }
    if (!part.usage_ok)
    {
        return "FATX (unreadable FAT)";
    }
    return format("FATX, %u KB clusters", part.usage.cluster_bytes / 1024);
}

} // namespace

void PartitionList::Create(HWND parent, int id)
{
    m_list = make_list(parent, id, LVS_SINGLESEL | LVS_NOSORTHEADER);
    add_column(m_list, ListColumn{L"Partition", 180, LVCFMT_LEFT});
    add_column(m_list, ListColumn{L"Start", 110, LVCFMT_RIGHT});
    add_column(m_list, ListColumn{L"Size", 110, LVCFMT_RIGHT});
    add_column(m_list, ListColumn{L"File system", 200, LVCFMT_LEFT});
    add_column(m_list, ListColumn{L"Used", 110, LVCFMT_RIGHT});
}

void PartitionList::FitColumns() const
{
    RECT client;
    GetClientRect(m_list, &client);
    int left_over = client.right;
    for (int column = 0; column < Header_GetItemCount(ListView_GetHeader(m_list)); column++)
    {
        if (column != STATE_COLUMN)
        {
            left_over -= ListView_GetColumnWidth(m_list, column);
        }
    }
    ListView_SetColumnWidth(m_list, STATE_COLUMN, std::max(left_over, scaled(m_list, 160)));
}

std::vector<std::string> PartitionList::Cells(const Part &part)
{
    return {partition_name(part.index),
            size_text(part.start * HDD_SECTOR_SIZE),
            size_text(part.sectors * HDD_SECTOR_SIZE),
            part_state(part),
            part.usage_ok ? size_text(part.usage.used_clusters * part.usage.cluster_bytes) : std::string()};
}

void PartitionList::Fill()
{
    ListView_DeleteAllItems(m_list);
    for (int row = 0; row < (int)m_shown.size(); row++)
    {
        add_row(m_list, m_shown[row][0]);
        for (int column = 1; column < (int)m_shown[row].size(); column++)
        {
            set_cell(m_list, row, column, m_shown[row][column]);
        }
    }
}

void PartitionList::Update()
{
    std::vector<std::vector<std::string>> cells;
    for (const Part &part : m_workspace.src.parts)
    {
        cells.push_back(Cells(part));
    }
    m_updating = true;
    if (cells != m_shown)
    {
        m_shown = cells;
        Fill();
    }
    if (selected_row(m_list) != m_workspace.selected && m_workspace.selected < (int)m_shown.size())
    {
        select_row(m_list, m_workspace.selected);
        ListView_EnsureVisible(m_list, m_workspace.selected, FALSE);
    }
    m_updating = false;
}

bool PartitionList::OnNotify(const NMHDR &header)
{
    if (m_updating || header.code != LVN_ITEMCHANGED)
    {
        return false;
    }
    const int row = selected_row(m_list);
    if (row < 0 || row == m_workspace.selected)
    {
        return false;
    }
    m_workspace.selected = row;
    return true;
}

LRESULT PartitionList::Draw(NMLVCUSTOMDRAW &draw) const
{
    if (draw.nmcd.dwDrawStage == CDDS_PREPAINT)
    {
        return CDRF_NOTIFYITEMDRAW;
    }
    if (draw.nmcd.dwDrawStage == CDDS_ITEMPREPAINT)
    {
        return CDRF_NOTIFYSUBITEMDRAW;
    }
    const size_t row = draw.nmcd.dwItemSpec;
    if (draw.nmcd.dwDrawStage == (CDDS_ITEMPREPAINT | CDDS_SUBITEM) && row < m_workspace.src.parts.size())
    {
        const Part &part = m_workspace.src.parts[row];
        const bool broken = draw.iSubItem == STATE_COLUMN && (part.resizing || !part.fits);
        draw.clrText = broken ? tone_color(TONE_ERROR) : tone_color(TONE_TEXT);
    }
    return CDRF_DODEFAULT;
}

} // namespace fatxgui
