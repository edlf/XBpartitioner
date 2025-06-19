// fatxgui: a window for fatxtool's work, made of Windows' own controls

#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>

#include "main_window.hpp"

using namespace fatxgui;

namespace
{

void init_common_controls()
{
    const INITCOMMONCONTROLSEX controls = {
        sizeof(controls), ICC_STANDARD_CLASSES | ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_PROGRESS_CLASS | ICC_LINK_CLASS};
    InitCommonControlsEx(&controls);
}

// An image on the command line opens at once
void open_argument(MainWindow &window)
{
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv == nullptr)
    {
        return;
    }
    if (argc >= 2)
    {
        window.OpenImage(argv[1]);
    }
    LocalFree(argv);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); // File dialogs
    init_common_controls();
    {
        MainWindow window; // Waits for a running job when destroyed
        window.Create(instance, show);
        open_argument(window);
        window.Run();
    }
    CoUninitialize();
    return 0;
}
