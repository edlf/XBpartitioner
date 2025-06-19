#define NOMINMAX
#include "partition_actions.hpp"

#include "part_actions.hpp"
#include "resize_dialog.hpp"
#include "resource.h"
#include "text.hpp"
#include "win_controls.hpp"

namespace fatxgui
{

const Part *PartitionActions::Selected() const
{
    return selected_part(m_workspace);
}

bool PartitionActions::IsEnabled(int id) const
{
    return part_action_enabled(m_workspace, id);
}

void PartitionActions::Run(int id, HWND owner)
{
    if (!IsEnabled(id))
    {
        return;
    }
    const Part part = *Selected();
    switch (id)
    {
    case ID_PART_CHECK:
        m_commands.Check(part);
        break;
    case ID_PART_BROWSE:
        m_browser.Open(m_workspace.src, part);
        break;
    case ID_PART_REPAIR:
        m_commands.Repair(part);
        break;
    case ID_PART_RESIZE:
        Resize(part, owner);
        break;
    case ID_PART_DEFRAGMENT:
        m_commands.Recluster(part, part.usage.cluster_bytes); // Rebuilt at the size it has
        break;
    case ID_PART_FINISH_RESIZE:
        m_commands.ResumeResize(part);
        break;
    }
}

void PartitionActions::Resize(const Part &part, HWND owner)
{
    ResizeDialog dialog(part);
    const DisabledWhile browser(m_browser.Window());
    if (dialog.Show(owner, IDD_RESIZE) == IDOK)
    {
        m_commands.AskResize(part, dialog.NewSectors(), dialog.Kind());
    }
}

void PartitionActions::Recluster(uint32_t cluster_bytes)
{
    const Part *part = Selected();
    if (part != nullptr && IsEnabled(ID_PART_DEFRAGMENT))
    {
        m_commands.Recluster(*part, cluster_bytes);
    }
}

void PartitionActions::UpdateMenu(HMENU menu) const
{
    for (int id = ID_PART_FIRST; id <= ID_PART_LAST; id++)
    {
        EnableMenuItem(menu, id, MF_BYCOMMAND | (IsEnabled(id) ? MF_ENABLED : MF_GRAYED));
    }
}

void PartitionActions::ShowMenu(HWND owner) const
{
    const Part *part = Selected();
    if (part == nullptr)
    {
        return;
    }
    const HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING | MF_DISABLED, 0, wide(partition_name(part->index)).c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_PART_CHECK, L"Check");
    AppendMenuW(menu, MF_STRING, ID_PART_BROWSE, L"Browse files");
    AppendMenuW(menu, MF_STRING, ID_PART_REPAIR, L"Repair...");
    AppendMenuW(menu, MF_STRING, ID_PART_RESIZE, L"Resize...");
    AppendMenuW(menu, MF_STRING, ID_PART_DEFRAGMENT, L"Defragment...");
    AppendMenuW(menu, MF_STRING, ID_PART_FINISH_RESIZE, L"Finish resize");
    UpdateMenu(menu);
    POINT at;
    GetCursorPos(&at);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, at.x, at.y, 0, owner, nullptr);
    DestroyMenu(menu);
}

} // namespace fatxgui
