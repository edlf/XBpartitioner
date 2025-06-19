#define NOMINMAX
#include "message_boxes.hpp"

#include <commctrl.h>

#include <vector>

#include "win_controls.hpp"
#include "windows_shell.hpp"

namespace fatxgui
{

namespace
{

const int FIRST_BUTTON = 101;
const int SECOND_BUTTON = 102;
const int RESTART_BUTTON = 103;

std::wstring joined(const std::vector<std::string> &lines)
{
    std::wstring text;
    for (const std::string &line : lines)
    {
        text += (text.empty() ? L"" : L"\n") + wide(line);
    }
    return text;
}

TASKDIALOGCONFIG task_dialog_for(HWND owner)
{
    TASKDIALOGCONFIG config = {sizeof(config)};
    config.hwndParent = owner;
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW | TDF_SIZE_TO_CONTENT;
    config.pszWindowTitle = APP_TITLE;
    return config;
}

HRESULT CALLBACK shield_on_restart(HWND dialog, UINT notification, WPARAM, LPARAM, LONG_PTR)
{
    if (notification == TDN_CREATED)
    {
        SendMessageW(dialog, TDM_SET_BUTTON_ELEVATION_REQUIRED_STATE, RESTART_BUTTON, TRUE);
    }
    return S_OK;
}

} // namespace

void answer_dialog(HWND owner, Dialogs &dialogs)
{
    const DialogText text = dialogs.Text(); // Answering may replace it
    const std::wstring title = wide(text.title);
    const std::wstring content = joined(text.lines);
    const std::wstring first = wide(text.button);
    const std::wstring second = wide(text.second_button);

    std::vector<TASKDIALOG_BUTTON> buttons;
    if (!first.empty())
    {
        buttons.push_back(TASKDIALOG_BUTTON{FIRST_BUTTON, first.c_str()});
    }
    if (!second.empty())
    {
        buttons.push_back(TASKDIALOG_BUTTON{SECOND_BUTTON, second.c_str()});
    }

    TASKDIALOGCONFIG config = task_dialog_for(owner);
    config.pszMainInstruction = title.c_str();
    config.pszContent = content.c_str();
    config.pButtons = buttons.data();
    config.cButtons = (UINT)buttons.size();
    config.dwCommonButtons = buttons.empty() ? TDCBF_OK_BUTTON : TDCBF_CANCEL_BUTTON;
    config.nDefaultButton = buttons.empty() ? IDOK : IDCANCEL; // Enter never writes
    config.pszMainIcon = buttons.empty() ? TD_INFORMATION_ICON : TD_WARNING_ICON;

    int chosen = IDCANCEL;
    TaskDialogIndirect(&config, &chosen, nullptr, nullptr);
    dialogs.Answer(chosen == FIRST_BUTTON ? 1 : chosen == SECOND_BUTTON ? 2 : 0);
}

void offer_elevation(HWND owner)
{
    const TASKDIALOG_BUTTON restart = {RESTART_BUTTON, L"Restart as administrator"};
    TASKDIALOGCONFIG config = task_dialog_for(owner);
    config.pszMainInstruction = L"Reading drives needs administrator rights.";
    config.pButtons = &restart;
    config.cButtons = 1;
    config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    config.pfCallback = shield_on_restart;

    int chosen = IDCANCEL;
    TaskDialogIndirect(&config, &chosen, nullptr, nullptr);
    if (chosen == RESTART_BUTTON)
    {
        restart_elevated(owner);
    }
}

} // namespace fatxgui
