#define NOMINMAX
#include "resize_dialog.hpp"

#include <algorithm>

#include "resource.h"
#include "text.hpp"
#include "tone.hpp"
#include "win_controls.hpp"

namespace fatxgui
{

namespace
{

const double SECTORS_PER_MB = 2048.0;

} // namespace

void ResizeDialog::OnInit()
{
    set_text(Window(), "Resize " + partition_name(m_part.index));
    set_text(Item(IDC_NOW),
             format("Now %s, %s used, %u KB clusters.",
                    megabytes_text(m_part.sectors).c_str(),
                    size_text(m_part.usage.used_clusters * m_part.usage.cluster_bytes).c_str(),
                    m_part.usage.cluster_bytes / 1024));
    if (m_part.index >= 0)
    {
        set_text(Item(IDC_MAXIMUM), "up to " + megabytes_text(m_part.max_sectors));
    }
    UseSize(m_part.sectors);
    m_ready = true;
    ReadSize();
}

// Every digit: a suggested size has to come back to the same sector
void ResizeDialog::UseSize(uint64_t sectors)
{
    set_text(Item(IDC_NEW_SIZE), format("%.17g", (double)sectors / SECTORS_PER_MB));
}

void ResizeDialog::ReadSize()
{
    const double max_mb = (double)m_part.max_sectors / SECTORS_PER_MB;
    const double mb = std::max(0.0, std::min(_wtof(window_text(Item(IDC_NEW_SIZE)).c_str()), max_mb));
    m_new_sectors = ((uint64_t)(mb * SECTORS_PER_MB)) & ~(uint64_t)(LBA_ALIGNMENT - 1);
    Update();
}

bool ResizeDialog::KeepsData() const
{
    return m_new_sectors != m_part.sectors && (m_kind == FATX_RESIZE_KIND_IN_PLACE || m_kind == FATX_RESIZE_KIND_MOVES);
}

void ResizeDialog::Update()
{
    const bool same = m_new_sectors == m_part.sectors;
    if (!same)
    {
        m_kind = FatxClassifyResize(m_part.sectors, m_part.usage, m_new_sectors);
    }
    const bool keeps = KeepsData();
    std::string verdict = "Type a new size: the status shows whether the data can be kept.";
    if (keeps)
    {
        verdict = m_kind == FATX_RESIZE_KIND_IN_PLACE ? "Keeps the data: only the size changes."
                                                      : "Keeps the data: the FAT changes size, clusters move and are renumbered.";
    }
    else if (!same)
    {
        verdict = "The data can't be kept at " + megabytes_text(m_new_sectors) + ".";
    }
    set_text(Item(IDC_VERDICT), verdict);
    InvalidateRect(Item(IDC_VERDICT), nullptr, TRUE); // Its color may change
    OfferKeepingSizes(!same && !keeps);
    EnableWindow(Item(IDOK), keeps);
}

void ResizeDialog::OfferKeepingSizes(bool offer)
{
    m_size_below = offer ? FatxKeepingSizeBelow(m_part.sectors, m_part.usage, m_new_sectors) : 0;
    m_size_above = offer ? FatxKeepingSizeAbove(m_part.sectors, m_part.usage, m_new_sectors) : 0;
    if (m_size_above > m_part.max_sectors)
    {
        m_size_above = 0;
    }
    show_control(Item(IDC_NEAREST), m_size_below != 0 || m_size_above != 0);
    OfferSize(IDC_SIZE_BELOW, m_size_below);
    OfferSize(IDC_SIZE_ABOVE, m_size_above);
}

void ResizeDialog::OfferSize(int button, uint64_t sectors)
{
    show_control(Item(button), sectors != 0);
    if (sectors != 0)
    {
        set_text(Item(button), megabytes_text(sectors));
    }
}

void ResizeDialog::OnCommand(int id, int code)
{
    if (id == IDC_NEW_SIZE && code == EN_CHANGE && m_ready)
    {
        ReadSize();
    }
    else if (id == IDC_SIZE_BELOW)
    {
        UseSize(m_size_below);
    }
    else if (id == IDC_SIZE_ABOVE)
    {
        UseSize(m_size_above);
    }
    else if (id == IDOK && KeepsData())
    {
        Close(IDOK);
    }
}

HBRUSH ResizeDialog::OnStaticColor(HWND control, HDC dc)
{
    if (control != Item(IDC_VERDICT) || m_new_sectors == m_part.sectors)
    {
        return nullptr;
    }
    return tone_brush(dc, KeepsData() ? TONE_GOOD : TONE_ERROR);
}

} // namespace fatxgui
