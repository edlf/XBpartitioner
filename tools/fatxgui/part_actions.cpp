// See part_actions.hpp

#include "part_actions.hpp"

#include "resource.h"

namespace fatxgui
{

namespace
{

bool can_check(const Part &part)
{
    return part.fits && part.fatx && !part.resizing;
}

bool can_resize(const Source &src, const Part &part)
{
    return src.Writable() && src.CanResize() && can_check(part) && part.usage_ok;
}

bool can_defragment(const Source &src, const Part &part)
{
    return src.CanRecluster() && !src.recluster_pending && can_check(part) && part.usage_ok;
}

} // namespace

const Part *selected_part(const Workspace &workspace)
{
    const int selected = workspace.selected;
    if (selected < 0 || selected >= (int)workspace.src.parts.size())
    {
        return nullptr;
    }
    return &workspace.src.parts[selected];
}

bool part_action_enabled(const Workspace &workspace, int id)
{
    const Part *part = selected_part(workspace);
    if (part == nullptr)
    {
        return false;
    }
    const Source &src = workspace.src;
    switch (id)
    {
    case ID_PART_CHECK:
    case ID_PART_BROWSE:
        return can_check(*part);
    case ID_PART_REPAIR:
        return src.Writable() && can_check(*part);
    case ID_PART_RESIZE:
        return can_resize(src, *part);
    case ID_PART_DEFRAGMENT:
        return can_defragment(src, *part);
    case ID_PART_FINISH_RESIZE:
        return part->fits && part->resizing && src.Writable() && src.CanResize();
    default:
        return false;
    }
}

} // namespace fatxgui
