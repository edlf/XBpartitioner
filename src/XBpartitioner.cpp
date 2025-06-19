// Startup, shutdown and the main loop. The rest of App is in app_*.cpp.

#include "stdafx.h"
#include "xbpartitioner.h"
#include "app_internal.h"

// Path of the running xbe, e.g. \Device\Harddisk0\Partition6\Apps\XBP\default.xbe
extern "C" __declspec(dllimport) ANSI_STRING XeImageFileName;

// HalReturnToFirmware(): the BIOS starts over and reads the partition tables again
static const DWORD HAL_REBOOT_ROUTINE = 1;

App::App()
    : m_layout(&g_Layout480), m_filesystems(*this), m_drives(ParseLaunchPath(XeImageFileName.Buffer, XeImageFileName.Length)), m_hdd(m_drives),
      m_has_secondary_drive(false), m_tables(m_hdd, m_drives), m_dialogs(m_ui, m_input, *this), m_menus(m_ui, m_input, m_dialogs),
      m_main_screen(m_ui, MainScreenSources{m_session, m_tables, m_filesystems}),
      m_editor(ScreenTools{m_ui, m_input, m_dialogs}, EditorSources{m_session, m_filesystems, m_settings}),
      m_fsck(m_dialogs, m_session, m_drives),
      m_writer(TableWriterParts{m_tables, m_session, m_filesystems, m_fsck, m_dialogs, m_settings, m_drives}),
      m_info(m_dialogs, InfoSources{m_tables, m_session, m_settings, m_drive, m_ui}),
      m_checks(StartupCheckParts{m_tables, m_session, m_hdd, m_dialogs, m_writer, m_fsck, m_info, m_settings, m_drives})
{
    memset(&m_drive, 0, sizeof(m_drive));

    m_ui.Init();
    m_layout = (m_ui.GetVideoMode() == VIDEO_MODE_720P) ? &g_Layout720 : &g_Layout480;
    LoadSettings();
    m_dialogs.Configure(m_layout, m_settings.Animations());
    m_menus.Configure(m_layout);
    m_main_screen.Configure(m_layout);
    m_editor.Configure(m_layout);

    XDEVICE_PREALLOC_TYPE deviceTypes[] = {
        {XDEVICE_TYPE_GAMEPAD, 4},
        {XDEVICE_TYPE_DEBUG_KEYBOARD, 1},
    };
    XInitDevices(ArrayLength(deviceTypes), deviceTypes);

    // Give the controllers time to be enumerated
    Sleep(2000);

    m_input.OpenPresentDevices();

    LoadDrive();
    m_has_secondary_drive = m_tables.HasLba48Patch() && m_hdd.HasSecondaryDrive();

    FadeIn();
}

App::~App()
{
    m_ui.Shutdown();
}

void App::MainLoop()
{
    // QuitToDashboard() doesn't return
    if (!m_checks.Run())
    {
        QuitToDashboard();
    }

    // One frame per pass: Present waits for the vertical blank
    while (true)
    {
        m_main_screen.UpdateSelectionBar();

        m_ui.BeginFrame();
        m_main_screen.Draw();
        m_main_screen.DrawControlsHint();
        m_ui.EndFrame();

        if (m_input.Read())
        {
            HandleMainScreenButtons(m_input.DigitalButtons(), m_input.AnalogButton());
        }
    }
}

// Only selects and opens the editor or menu, so a stray press can't write anything
void App::HandleMainScreenButtons(int buttons, int analog)
{
    const int direction = (buttons & XINPUT_GAMEPAD_DPAD_UP) ? -1 : (buttons & XINPUT_GAMEPAD_DPAD_DOWN) ? 1 : 0;

    m_main_screen.MoveSelection(direction);
    if (direction != 0)
    {
        return;
    }

    if (analog == XINPUT_GAMEPAD_A)
    {
        m_editor.Run(m_main_screen.SelectedPartition());
    }
    else if (buttons & XINPUT_GAMEPAD_START)
    {
        DisplayStartMenu();
    }
}



// True for Exit; warns first about unwritten changes
bool App::ConfirmExit()
{
    if (m_session.Changes().Any())
    {
        static const LPCWSTR lines[] = {
            L"The partition table has changes that were not written.",
            L"They will be lost when you exit.",
        };
        return m_dialogs.ConfirmWarning(lines, ArrayLength(lines), L"Exit");
    }

    const LPCWSTR lines[] = {
        m_tables.RestartNeeded() ? L"Exit and restart the Xbox, so it uses the new table?" : L"Exit XBpartitioner and return to the dashboard?",
    };
    return m_dialogs.RunDialog(DialogText{L"Exit", COLOR_WHITE, lines, ArrayLength(lines)}, DialogButtons{L"Exit", L"Cancel"});
}

// Does not return. After writing the secondary drive's table, launching the
// dashboard isn't enough: the BIOS would keep using the old one.
void App::QuitToDashboard()
{
    FadeOut();
    m_ui.Shutdown();

    if (m_tables.RestartNeeded())
    {
        HalReturnToFirmware(HAL_REBOOT_ROUTINE);
    }

    LD_LAUNCH_DASHBOARD LaunchDashData = {XLD_LAUNCH_DASHBOARD_MAIN_MENU};
    XLaunchNewImage(NULL, (LAUNCH_DATA *)&LaunchDashData);
}

void __cdecl main()
{
    App app;
    app.MainLoop();
}
