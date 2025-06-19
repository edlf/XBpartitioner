#ifndef FATXGUI_PART_ACTIONS_HPP_
#define FATXGUI_PART_ACTIONS_HPP_

// Which of the Partition menu's commands (ID_PART_* in resource.h) can be
// done to the selected partition, for every window that offers them

#include "workspace.hpp"

namespace fatxgui
{

// The selected partition; null if there is none
const Part *selected_part(const Workspace &workspace);

bool part_action_enabled(const Workspace &workspace, int id);

} // namespace fatxgui

#endif // FATXGUI_PART_ACTIONS_HPP_
