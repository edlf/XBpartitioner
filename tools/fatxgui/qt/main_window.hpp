#ifndef FATXGUI_QT_MAIN_WINDOW_HPP_
#define FATXGUI_QT_MAIN_WINDOW_HPP_

// The main window: open a disk image, a partition image or an Xbox drive, see
// its partitions and run fatxtool's commands on them. Slow work runs on a
// worker thread behind the progress window; nothing else can start meanwhile.
//
// No globals: it owns the log, the job runner, the dialogs, what's open
// (Workspace), the commands and the views, and hands each the others it needs.

#include <QMainWindow>

#include <filesystem>
#include <memory>
#include <string>

#include "activity_log.hpp"
#include "commands.hpp"
#include "dialogs.hpp"
#include "drive_choice.hpp"
#include "job_runner.hpp"
#include "workspace.hpp"

class QComboBox;
class QLabel;
class QMenu;
class QProgressBar;
class QPushButton;
class QTextEdit;
class QTimer;
class QTreeWidget;

namespace fatxgui
{

class DiskMap;
class FileBrowser;
class ProgressDialog;

class MainWindow : public QMainWindow
{
  public:
    MainWindow();
    // Waits for a running job, while what it uses still exists
    ~MainWindow() override;

    // An image named on the command line or dropped on the window
    void OpenImage(const std::filesystem::path &path);
    // Not while a job writes (the progress window says why instead)
    void TryClose();
    void CancelJob();

  protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

  private:
    void CreateMenus();
    QWidget *CreateSelectedPanel();
    QWidget *CreateBanner();

    void PickImage();
    void CreateImage();
    // The drive dialog for a choice, looking at the drives first if needed
    void PickDrive(DriveChoice &choice);
    void ShowDriveDialog(DriveChoice &choice);
    void RunPartAction(int id);
    void ShowPartMenu(const QPoint &at);
    void Recluster();

    // Brings what's on screen up to date: collects a finished job, shows the
    // progress of a running one, and asks or tells what's waiting
    void Sync();
    // False once nothing is left to do
    bool SyncStep();
    void ShowProgress();
    void HideProgress();
    void RecyclePcFiles();
    void UpdateViews();
    // The partition views, after the selection moved
    void UpdateSelection();
    void UpdateLog();
    void UpdateBanner();
    void UpdatePartitions();
    void UpdateSelectedPanel();
    uint32_t ChosenClusterBytes() const;
    void UpdateClusterButton();

    bool m_syncing = false;
    bool m_closing = false;
    bool m_updating_list = false;
    DriveChoice *m_drive_choice = nullptr; // Waiting for the drives to be looked at
    bool m_root_explained = false;

    // The job runner comes after what its jobs use: it waits for them
    ActivityLog m_log;
    Dialogs m_dialogs;
    Workspace m_workspace;
    std::unique_ptr<JobRunner> m_jobs;
    std::unique_ptr<Commands> m_commands;

    OpenDriveChoice m_open_drive;
    FormatFatxChoice m_format_fatx;
    FormatXboxChoice m_format_xbox;

    QLabel *m_source = nullptr;
    DiskMap *m_map = nullptr;
    QTreeWidget *m_partitions = nullptr;
    std::vector<std::vector<std::string>> m_partition_cells; // As shown
    QWidget *m_banner = nullptr;
    QLabel *m_banner_text = nullptr;
    QPushButton *m_banner_button = nullptr;
    QWidget *m_selected = nullptr;
    QLabel *m_summary_title = nullptr;
    QProgressBar *m_usage = nullptr;
    QLabel *m_summary = nullptr;
    QLabel *m_status = nullptr;
    std::vector<std::pair<int, QPushButton *>> m_action_buttons;
    QComboBox *m_cluster_size = nullptr;
    QPushButton *m_cluster_change = nullptr;
    QTextEdit *m_log_view = nullptr;
    size_t m_log_shown = 0;
    QMenu *m_part_menu = nullptr;
    QAction *m_reload = nullptr;
    ProgressDialog *m_progress = nullptr;
    QTimer *m_progress_timer = nullptr;
    FileBrowser *m_browser = nullptr;
};

} // namespace fatxgui

#endif // FATXGUI_QT_MAIN_WINDOW_HPP_
