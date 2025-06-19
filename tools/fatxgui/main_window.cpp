// The main window, see main_window.hpp

#define NOMINMAX
#include "main_window.hpp"

#include <commctrl.h>
#include <richedit.h>

#include "message_boxes.hpp"
#include "new_image_dialog.hpp"
#include "resource.h"
#include "text.hpp"
#include "windows_shell.hpp"

namespace fatxgui
{

namespace
{

const wchar_t CLASS_NAME[] = L"fatxgui";
const UINT_PTR PROGRESS_TIMER = 1;
const UINT PROGRESS_INTERVAL_MS = 100;

void register_main_class(HINSTANCE instance, WNDPROC procedure)
{
    WNDCLASSEXW type = {sizeof(type)};
    type.lpfnWndProc = procedure;
    type.hInstance = instance;
    type.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    type.lpszMenuName = MAKEINTRESOURCEW(IDR_MAIN_MENU);
    type.lpszClassName = CLASS_NAME;
    RegisterClassExW(&type);
}

} // namespace

MainWindow::~MainWindow()
{
    m_jobs.reset();
}

void MainWindow::Create(HINSTANCE instance, int show)
{
    register_main_class(instance, Procedure);
    m_accelerators = LoadAcceleratorsW(instance, MAKEINTRESOURCEW(IDR_ACCELERATORS));
    CreateWindowExW(WS_EX_CONTROLPARENT,
                    CLASS_NAME,
                    APP_TITLE,
                    WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                    CW_USEDEFAULT,
                    CW_USEDEFAULT,
                    CW_USEDEFAULT,
                    CW_USEDEFAULT,
                    nullptr,
                    nullptr,
                    instance,
                    this);
    accept_dropped_files(m_window);
    CreateParts();
    CreateControls();
    ApplyFont();
    m_ready = true;
    SetWindowPos(m_window, nullptr, 0, 0, scaled(m_window, 1000), scaled(m_window, 760), SWP_NOMOVE | SWP_NOZORDER);

    m_log.Add(TONE_DIM, "Open a disk image, a partition image or an Xbox drive. Images are changed in place: work on a copy.");
    ShowWindow(m_window, show);
    Sync();
}

void MainWindow::CreateParts()
{
    const HWND window = m_window;
    m_jobs = std::make_unique<JobRunner>([window]() { PostMessageW(window, WM_FATXGUI_SYNC, 0, 0); },
                                         [this](const std::string &why) { m_commands->JobFailed(why); });
    m_commands = std::make_unique<Commands>(CommandParts{m_log, *m_jobs, m_dialogs, m_workspace});
    m_browser = std::make_unique<FileBrowser>(*m_commands, m_window);
    m_actions = std::make_unique<PartitionActions>(*m_commands, m_workspace, *m_browser);
    m_selected = std::make_unique<SelectedPanel>(m_workspace, *m_actions);
    m_banner = std::make_unique<Banner>(*m_commands, m_workspace);
}

// In tab order
void MainWindow::CreateControls()
{
    make_label(m_window, IDC_SOURCE);
    m_map.Create(m_window, IDC_DISK_MAP);
    m_partitions.Create(m_window, IDC_PARTITIONS);
    m_banner->Create(m_window);
    m_selected->Create(m_window);
    m_log_view.Create(m_window, IDC_LOG);
}

void MainWindow::ApplyFont()
{
    m_font.Create(m_window);
    m_font.ApplyToChildren(m_window);
    m_selected->SetFont(m_font);
    m_map.SetFont(m_font.Normal());
}

// Source, map, partitions, banner, the selected partition, the log
void MainWindow::Layout()
{
    RECT client;
    GetClientRect(m_window, &client);
    const int margin = scaled(m_window, 10);
    const int left = margin;
    const int right = client.right - margin;
    int top = margin / 2;
    const int line = scaled(m_window, 20);
    place(GetDlgItem(m_window, IDC_SOURCE), RECT{left, top, right, top + line});
    top += line + margin / 2;
    const bool has_map = m_workspace.src.HasPartitions();
    show_control(m_map.Window(), has_map);
    if (has_map)
    {
        const int map_height = scaled(m_window, 36);
        place(m_map.Window(), RECT{left, top, right, top + map_height});
        top += map_height + margin;
    }

    const int log_height = (client.bottom - top) * 28 / 100;
    const int log_top = client.bottom - margin - log_height;
    place(m_log_view.Window(), RECT{left, log_top, right, client.bottom - margin});
    const int selected_top = log_top - margin - m_selected->Height();
    m_selected->Place(RECT{left, selected_top, right, log_top - margin});

    int list_bottom = selected_top - margin;
    if (m_banner->IsShown())
    {
        m_banner->Place(RECT{left, list_bottom - m_banner->Height(), right, list_bottom});
        list_bottom -= m_banner->Height() + margin;
    }
    place(m_partitions.Window(), RECT{left, top, right, list_bottom});
    m_partitions.FitColumns();
    InvalidateRect(m_window, nullptr, TRUE);
}

void MainWindow::OpenImage(const std::filesystem::path &path)
{
    // Not while something else is going on
    if (!m_jobs->Busy() && IsWindowEnabled(m_window))
    {
        m_commands->OpenImage(path);
        Sync();
    }
}

void MainWindow::Run()
{
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        if (m_browser->Translate(message))
        {
            continue;
        }
        if (m_progress.Window() != nullptr && IsDialogMessageW(m_progress.Window(), &message))
        {
            continue;
        }
        const bool ours = message.hwnd == m_window || IsChild(m_window, message.hwnd);
        if (ours && (TranslateAcceleratorW(m_window, m_accelerators, &message) || IsDialogMessageW(m_window, &message)))
        {
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

void MainWindow::PickImage()
{
    std::wstring path;
    const DisabledWhile browser(m_browser->Window());
    if (pick_file(m_window, false, &path))
    {
        m_commands->OpenImage(path);
    }
}

void MainWindow::CreateImage()
{
    NewImageDialog dialog;
    const DisabledWhile browser(m_browser->Window());
    if (dialog.Show(m_window, IDD_NEW_IMAGE) == IDOK)
    {
        m_commands->Make(dialog.Spec());
    }
}

void MainWindow::Reload()
{
    if (m_workspace.src.type != Source::NONE)
    {
        m_commands->Reload();
    }
}

void MainWindow::PickDrive(DriveChoice &choice)
{
    if (!is_elevated())
    {
        const DisabledWhile browser(m_browser->Window());
        offer_elevation(m_window);
        return;
    }
    m_drive_choice = &choice; // Sync shows it once the drives were looked at
    // Each time: drives come and go, and what's on them changes
    m_commands->ForgetDrives();
    m_commands->ScanDrives();
}

void MainWindow::ShowDriveDialog(DriveChoice &choice)
{
    DriveDialog dialog(choice, m_workspace.drives);
    const DisabledWhile browser(m_browser->Window());
    const INT_PTR result = dialog.Show(m_window, IDD_DRIVES);
    if (result == IDOK)
    {
        choice.Choose(*m_commands, dialog.Picked());
    }
    else if (result == DriveDialog::LOOK_AGAIN)
    {
        PickDrive(choice);
    }
}

void MainWindow::Sync()
{
    if (m_syncing || !m_ready) // A modal dialog's loop can bring us back here
    {
        return;
    }
    m_syncing = true;
    while (SyncStep())
    {
    }
    m_syncing = false;
}

void MainWindow::EnableBrowser(bool enabled)
{
    if (m_browser->Window() != nullptr)
    {
        EnableWindow(m_browser->Window(), enabled);
    }
}

void MainWindow::ShowProgress()
{
    EnableBrowser(false);
    m_progress.Show(m_window, m_jobs->Status());
    SetTimer(m_window, PROGRESS_TIMER, PROGRESS_INTERVAL_MS, nullptr);
}

bool MainWindow::SyncStep()
{
    if (m_jobs->CollectFinished())
    {
        return true; // It may have started the next one, or have something to say
    }
    m_log_view.Update(m_log);
    if (m_jobs->Busy())
    {
        ShowProgress();
        return false;
    }
    KillTimer(m_window, PROGRESS_TIMER);
    ShutdownBlockReasonDestroy(m_window);
    if (m_progress.IsShown()) // It was disabled for the job
    {
        EnableBrowser(true);
    }
    m_progress.Hide();
    if (!m_workspace.to_recycle.empty())
    {
        RecyclePcFiles();
        return true;
    }
    UpdateViews();
    if (m_dialogs.IsOpen())
    {
        const DisabledWhile browser(m_browser->Window());
        answer_dialog(m_window, m_dialogs);
        return true;
    }
    if (m_drive_choice != nullptr)
    {
        DriveChoice &choice = *m_drive_choice;
        m_drive_choice = nullptr;
        if (m_workspace.drives_scanned)
        {
            ShowDriveDialog(choice);
            return true;
        }
    }
    return false;
}

// PC files deleted, or moved into a partition
void MainWindow::RecyclePcFiles()
{
    std::vector<std::filesystem::path> moved;
    moved.swap(m_workspace.to_recycle);
    const DisabledWhile browser(m_browser->Window());
    if (!recycle_files(m_window, moved))
    {
        m_log.Add(TONE_WARN, "  Not all of it was moved to the Recycle Bin.");
    }
    m_workspace.copies_to_pc++; // The browser reads the PC folder again
}

void MainWindow::UpdateViews()
{
    const Source &src = m_workspace.src;
    const bool open = src.type != Source::NONE;
    set_text(GetDlgItem(m_window, IDC_SOURCE),
             open ? src.Kind() + ":  " + src.name : std::string("Nothing open. Drop an image on the window, or use the File menu."));
    set_text(m_window, (open ? src.name + " - " : std::string()) + utf8(APP_TITLE));
    m_banner->Update();
    UpdateSelection();
    m_browser->CatchUp(m_workspace);
    Layout();
}

void MainWindow::UpdateSelection()
{
    m_partitions.Update();
    m_map.Update();
    m_selected->Update();
}

void MainWindow::OnCommand(int id, int code)
{
    switch (id)
    {
    case IDOK: // Enter
        click_focused_button();
        return;
    case ProgressWindow::CANCEL_COMMAND:
        m_jobs->Cancel();
        break;
    case ID_OPEN_IMAGE:
        PickImage();
        break;
    case ID_OPEN_DRIVE:
        PickDrive(m_open_drive);
        break;
    case ID_FORMAT_DRIVE:
        PickDrive(m_format_fatx);
        break;
    case ID_FORMAT_XBOX:
        PickDrive(m_format_xbox);
        break;
    case ID_CREATE_IMAGE:
        CreateImage();
        break;
    case ID_RELOAD:
        Reload();
        break;
    case ID_EXIT:
        PostMessageW(m_window, WM_CLOSE, 0, 0);
        return;
    case IDC_BANNER_BUTTON:
        m_banner->Click();
        break;
    case IDC_CLUSTER_SIZE:
        if (code == CBN_SELCHANGE)
        {
            m_selected->UpdateClusterButton();
        }
        return;
    case IDC_CLUSTER_CHANGE:
        m_selected->ChangeClusterSize();
        break;
    case ID_LOG_COPY:
    case ID_LOG_COPY_ALL:
    case ID_LOG_SELECT_ALL:
        m_log_view.OnCommand(id);
        return;
    default:
        if (id < ID_PART_FIRST || id > ID_PART_LAST)
        {
            return; // A control's other notifications
        }
        m_actions->Run(id, m_window);
        break;
    }
    Sync();
}

LRESULT MainWindow::OnNotify(NMHDR &header)
{
    if (header.idFrom == IDC_LOG && header.code == EN_MSGFILTER)
    {
        m_log_view.OnFilteredMessage((LPARAM)&header);
        return 0;
    }
    if (header.idFrom != IDC_PARTITIONS)
    {
        return 0;
    }
    if (header.code == NM_CUSTOMDRAW)
    {
        return m_partitions.Draw((NMLVCUSTOMDRAW &)header);
    }
    if (m_partitions.OnNotify(header))
    {
        UpdateSelection();
    }
    else if (header.code == NM_RCLICK)
    {
        m_actions->ShowMenu(m_window);
    }
    return 0;
}

LRESULT MainWindow::OnStaticColor(HWND control, HDC dc)
{
    HBRUSH brush = m_selected->OnStaticColor(control, dc);
    if (brush == nullptr)
    {
        brush = m_banner->OnStaticColor(control, dc);
    }
    if (brush == nullptr)
    {
        return DefWindowProcW(m_window, WM_CTLCOLORSTATIC, (WPARAM)dc, (LPARAM)control);
    }
    return (LRESULT)brush;
}

void MainWindow::OnDrop(HDROP drop)
{
    const std::vector<std::filesystem::path> dropped = dropped_files(drop);
    if (!dropped.empty())
    {
        OpenImage(dropped[0]);
    }
}

void MainWindow::OnMapClick(int part, bool right)
{
    m_workspace.selected = part;
    UpdateSelection();
    if (right)
    {
        m_actions->ShowMenu(m_window);
    }
}

void MainWindow::OnMenuOpening(HMENU menu)
{
    m_actions->UpdateMenu(menu);
    EnableMenuItem(menu, ID_RELOAD, m_workspace.src.type != Source::NONE ? MF_ENABLED : MF_GRAYED);
}

void MainWindow::Close()
{
    if (m_jobs->CanClose())
    {
        m_jobs->Cancel(); // A copy to the PC would otherwise run on
        DestroyWindow(m_window);
    }
    else
    {
        Sync(); // The progress window says why not
    }
}

// Windows is shutting down or signing out: it shows the reason, and the user
// can wait or go on
bool MainWindow::CanEndSession()
{
    if (m_jobs->CanClose())
    {
        return true;
    }
    ShutdownBlockReasonCreate(m_window, L"Writing to an image or a drive: stopping now can damage it.");
    return false;
}

LRESULT MainWindow::Handle(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_ready)
    {
        return DefWindowProcW(m_window, message, wparam, lparam);
    }
    switch (message)
    {
    case WM_SIZE:
        if (wparam != SIZE_MINIMIZED)
        {
            Layout();
        }
        return 0;
    case WM_COMMAND:
        OnCommand(LOWORD(wparam), HIWORD(wparam));
        return 0;
    case WM_NOTIFY:
        return OnNotify(*(NMHDR *)lparam);
    case WM_INITMENUPOPUP:
        OnMenuOpening((HMENU)wparam);
        return 0;
    case WM_CTLCOLORSTATIC:
        return OnStaticColor((HWND)lparam, (HDC)wparam);
    case WM_FATXGUI_MAP_CLICK:
        OnMapClick((int)wparam, lparam != 0);
        return 0;
    case WM_FATXGUI_SYNC:
    case WM_TIMER:
        Sync();
        return 0;
    case WM_DROPFILES:
        OnDrop((HDROP)wparam);
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lparam)->ptMinTrackSize = POINT{scaled(m_window, 720), scaled(m_window, 600)};
        return 0;
    case WM_DPICHANGED:
        ApplyFont();
        place(m_window, *(const RECT *)lparam);
        return 0;
    case WM_QUERYENDSESSION:
        return CanEndSession() ? TRUE : FALSE;
    case WM_CLOSE:
        Close();
        return 0;
    case WM_DESTROY:
        m_ready = false;
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(m_window, message, wparam, lparam);
    }
}

LRESULT CALLBACK MainWindow::Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NCCREATE)
    {
        MainWindow *created = (MainWindow *)((const CREATESTRUCTW *)lparam)->lpCreateParams;
        created->m_window = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)created);
    }
    MainWindow *main = (MainWindow *)GetWindowLongPtrW(window, GWLP_USERDATA);
    return main != nullptr ? main->Handle(message, wparam, lparam) : DefWindowProcW(window, message, wparam, lparam);
}

} // namespace fatxgui
