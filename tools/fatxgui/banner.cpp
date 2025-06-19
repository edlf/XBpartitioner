#define NOMINMAX
#include "banner.hpp"

#include "resource.h"
#include "text.hpp"
#include "tone.hpp"
#include "win_controls.hpp"

namespace fatxgui
{

void Banner::Create(HWND parent)
{
    m_parent = parent;
    make_label(parent, IDC_BANNER);
    make_button(parent, L"", IDC_BANNER_BUTTON);
}

bool Banner::IsShown() const
{
    return m_workspace.src.recluster_pending || m_workspace.src.type == Source::DRIVE;
}

int Banner::Height() const
{
    return scaled(m_parent, 26);
}

void Banner::Place(const RECT &where)
{
    const HWND button = GetDlgItem(m_parent, IDC_BANNER_BUTTON);
    const int left = where.right - button_width(button);
    place(button, RECT{left, where.top, where.right, where.bottom});
    place(GetDlgItem(m_parent, IDC_BANNER), RECT{where.left, where.top + scaled(m_parent, 5), left - scaled(m_parent, 8), where.bottom});
}

void Banner::Update()
{
    const HWND label = GetDlgItem(m_parent, IDC_BANNER);
    const HWND button = GetDlgItem(m_parent, IDC_BANNER_BUTTON);
    show_control(label, IsShown());
    show_control(button, IsShown());

    const Source &src = m_workspace.src;
    const TrimPlan &trim = m_workspace.trim;
    bool enabled = true;
    if (src.recluster_pending)
    {
        set_text(label, format("A change to %u KB clusters didn't finish: the partition is unusable until it does.", src.plan.new_cluster_bytes / 1024));
        set_text(button, "Finish it");
    }
    else if (!trim.ready)
    {
        set_text(label, "TRIM tells an SSD which space is unused.");
        set_text(button, "Find free space to TRIM");
    }
    else
    {
        set_text(label, format("Free to trim: %s in %u ranges.", size_text(trim.bytes).c_str(), (unsigned)trim.ranges.size()));
        set_text(button, "TRIM now...");
        enabled = trim.identified && trim.supported && !trim.ranges.empty();
    }
    EnableWindow(button, enabled);
    InvalidateRect(label, nullptr, TRUE);
}

void Banner::Click()
{
    if (m_workspace.src.recluster_pending)
    {
        m_commands.ResumeRecluster();
    }
    else if (!m_workspace.trim.ready)
    {
        m_commands.FindTrim();
    }
    else
    {
        m_commands.AskTrim();
    }
}

HBRUSH Banner::OnStaticColor(HWND control, HDC dc) const
{
    if (control != GetDlgItem(m_parent, IDC_BANNER) || !m_workspace.src.recluster_pending)
    {
        return nullptr;
    }
    return tone_brush(dc, TONE_ERROR);
}

} // namespace fatxgui
