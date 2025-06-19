#ifndef FATXGUI_MESSAGE_BOXES_HPP_
#define FATXGUI_MESSAGE_BOXES_HPP_

// The task dialogs: confirmations, messages and the administrator question

#include <windows.h>

#include "dialogs.hpp"

namespace fatxgui
{

// Shows the open confirmation or message and runs the answer's action
void answer_dialog(HWND owner, Dialogs &dialogs);

// Offers to restart as administrator, which reading drives needs
void offer_elevation(HWND owner);

} // namespace fatxgui

#endif // FATXGUI_MESSAGE_BOXES_HPP_
