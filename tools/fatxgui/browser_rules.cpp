// See browser_rules.hpp

#include "browser_rules.hpp"

#include "resource.h"

namespace fatxgui
{

namespace
{

// From the active pane to the other one
bool can_copy(const BrowserState &state)
{
    if (state.on_pc)
    {
        return state.partition_writable && !state.at_drives && state.selected > 0;
    }
    return state.partition_ready && !state.at_drives;
}

bool pc_enabled(const BrowserState &state, int id)
{
    const bool in_folder = !state.at_drives;
    switch (id)
    {
    case ID_FILE_VIEW:
    case ID_FILE_EDIT:
        return in_folder && state.one_file;
    case ID_FILE_RENAME:
        return in_folder && state.selected == 1;
    case ID_FILE_DELETE:
        return in_folder && state.selected > 0;
    case ID_FILE_PROPERTIES:
        return in_folder && state.selected == 1;
    case ID_FILE_NEW_FOLDER:
    case ID_GO_EXPLORER:
        return in_folder;
    case ID_VOLUME_LABEL:
        return state.partition_writable;
    default:
        return true;
    }
}

bool partition_enabled(const BrowserState &state, int id)
{
    switch (id)
    {
    case ID_FILE_VIEW:
        return state.one_file;
    case ID_FILE_RENAME:
        return state.partition_writable && state.selected == 1;
    case ID_FILE_DELETE:
        return state.partition_writable && state.selected > 0;
    case ID_FILE_PROPERTIES:
        return state.selected == 1;
    case ID_FILE_NEW_FOLDER:
    case ID_VOLUME_LABEL:
        return state.partition_writable;
    case ID_FILE_EDIT:
    case ID_GO_EXPLORER:
        return false;
    default:
        return true;
    }
}

} // namespace

bool browser_action_enabled(const BrowserState &state, int id)
{
    if (id == ID_FILE_COPY)
    {
        return can_copy(state);
    }
    if (id == ID_FILE_MOVE)
    {
        return can_copy(state) && state.selected > 0 && state.partition_writable;
    }
    return state.on_pc ? pc_enabled(state, id) : partition_enabled(state, id);
}

} // namespace fatxgui
