#ifndef FATXGUI_MAIN_WINDOW_HPP_
#define FATXGUI_MAIN_WINDOW_HPP_

// The main window: open a disk image, a partition image or an Xbox drive, see
// its partitions and run fatxtool's commands on them. Slow work runs on a
// worker thread behind the progress window; nothing else can start meanwhile.
//
// Like fatxtool, only images are ever written. Drives are read, and TRIMmed.
//
// No globals: it owns the log, the job runner, the dialogs, what's open
// (Workspace), the commands and the views, and hands each the others it needs.

#include <windows.h>
#include <shellapi.h>

#include <filesystem>
#include <memory>

#include "activity_log.hpp"
#include "banner.hpp"
#include "commands.hpp"
#include "dialogs.hpp"
#include "disk_map.hpp"
#include "drive_dialog.hpp"
#include "file_browser.hpp"
#include "job_runner.hpp"
#include "log_view.hpp"
#include "partition_actions.hpp"
#include "partition_list.hpp"
#include "progress_window.hpp"
#include "selected_panel.hpp"
#include "win_controls.hpp"
#include "workspace.hpp"

namespace fatxgui
{

class MainWindow
{
  public:
    MainWindow() = default;
    // Waits for a running job, while what it uses still exists
    ~MainWindow();
    MainWindow(const MainWindow &) = delete;
    MainWindow &operator=(const MainWindow &) = delete;

    // Creates and shows the window; files can be dropped on it
    void Create(HINSTANCE instance, int show);
    // An image named on the command line or dropped on the window
    void OpenImage(const std::filesystem::path &path);
    // Until the window closes
    void Run();

  private:
    static LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT Handle(UINT message, WPARAM wparam, LPARAM lparam);
    void CreateParts();
    void CreateControls();
    void ApplyFont();
    void Layout();
    void OnCommand(int id, int code);
    LRESULT OnNotify(NMHDR &header);
    LRESULT OnStaticColor(HWND control, HDC dc);
    void OnDrop(HDROP drop);
    void OnMapClick(int part, bool right);
    void OnMenuOpening(HMENU menu);
    // Not while a job writes (the progress window says why instead)
    void Close();
    bool CanEndSession();

    void PickImage();
    void CreateImage();
    void Reload();
    // The drive dialog for a choice, looking at the drives first if needed
    void PickDrive(DriveChoice &choice);
    void ShowDriveDialog(DriveChoice &choice);

    // Brings what's on screen up to date: collects a finished job, shows the
    // progress of a running one, and asks or tells what's waiting
    void Sync();
    // False once nothing is left to do
    bool SyncStep();
    void ShowProgress();
    void RecyclePcFiles();
    void EnableBrowser(bool enabled);
    void UpdateViews();
    // The partition views, after the selection moved
    void UpdateSelection();

    HWND m_window = nullptr;
    HACCEL m_accelerators = nullptr;
    UiFont m_font;
    bool m_ready = false; // The parts and controls exist
    bool m_syncing = false;
    DriveChoice *m_drive_choice = nullptr; // Waiting for the drives to be looked at

    // The job runner comes after what its jobs use: it waits for them
    ActivityLog m_log;
    Dialogs m_dialogs;
    Workspace m_workspace;
    std::unique_ptr<JobRunner> m_jobs;
    std::unique_ptr<Commands> m_commands;
    std::unique_ptr<FileBrowser> m_browser;
    std::unique_ptr<PartitionActions> m_actions;
    std::unique_ptr<SelectedPanel> m_selected;
    std::unique_ptr<Banner> m_banner;

    ProgressWindow m_progress;
    DiskMap m_map{m_workspace};
    PartitionList m_partitions{m_workspace};
    LogView m_log_view;

    OpenDriveChoice m_open_drive;
    FormatFatxChoice m_format_fatx;
    FormatXboxChoice m_format_xbox;
};

} // namespace fatxgui

#endif // FATXGUI_MAIN_WINDOW_HPP_
