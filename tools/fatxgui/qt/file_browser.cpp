// See file_browser.hpp

#include "file_browser.hpp"

#include <QAction>
#include <QCloseEvent>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QSplitter>
#include <QVBoxLayout>

#include "browser_rules.hpp"
#include "desktop.hpp"
#include "dialogs.hpp"
#include "file_preview.hpp"
#include "platform.hpp"
#include "qt_dialogs.hpp"
#include "qt_util.hpp"
#include "resource.h"
#include "text.hpp"

namespace fatxgui
{

namespace fs = std::filesystem;

namespace
{

const size_t VIEW_BYTES = 64 * 1024;

struct KeyButton
{
    int id;
    const char *text;
};
const KeyButton KEY_BUTTONS[] = {{ID_FILE_RENAME, "F2 Rename"},
                                 {ID_FILE_VIEW, "F3 View"},
                                 {ID_FILE_EDIT, "F4 Edit"},
                                 {ID_FILE_COPY, "F5 Copy"},
                                 {ID_FILE_MOVE, "F6 Move"},
                                 {ID_FILE_NEW_FOLDER, "F7 New folder"},
                                 {ID_FILE_DELETE, "F8 Delete"}};

class RecycleAction : public DialogAction
{
  public:
    RecycleAction(Commands &commands, const std::vector<fs::path> &paths) : m_commands(commands), m_paths(paths)
    {
    }
    void Run() override
    {
        m_commands.RecycleOnPc(m_paths);
    }

  private:
    Commands &m_commands;
    const std::vector<fs::path> m_paths;
};

bool read_file_start(const fs::path &path, std::vector<unsigned char> *data)
{
    FILE *file = open_file(path, "rb");
    if (file == nullptr)
    {
        return false;
    }
    data->resize(VIEW_BYTES);
    data->resize(fread(data->data(), 1, data->size(), file));
    fclose(file);
    return true;
}

} // namespace

FileBrowser::FileBrowser(Commands &commands, std::function<void()> sync, QWidget *owner)
    : QMainWindow(owner, Qt::Window), m_commands(commands), m_sync(std::move(sync))
{
    QWidget *central = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(central);
    QSplitter *panes = new QSplitter(Qt::Horizontal);
    m_local_view = new PaneView(m_local, SIDE_PC);
    m_fatx_view = new PaneView(m_fatx, SIDE_PARTITION);
    panes->addWidget(m_local_view);
    panes->addWidget(m_fatx_view);
    panes->setChildrenCollapsible(false);
    panes->setStretchFactor(0, 1);
    panes->setStretchFactor(1, 1);
    panes->setSizes({1000, 1000}); // Halves
    layout->addWidget(panes, 1);

    QHBoxLayout *keys = new QHBoxLayout;
    for (const KeyButton &key : KEY_BUTTONS)
    {
        QPushButton *button = new QPushButton(key.text);
        button->setFocusPolicy(Qt::NoFocus); // The commands act on the list, not the button
        const int id = key.id;
        connect(button, &QPushButton::clicked, this, [this, id]() { Run(id); });
        keys->addWidget(button);
        m_keys[id] = button;
    }
    layout->addLayout(keys);
    setCentralWidget(central);
    CreateMenus();

    for (BrowserSide side : {SIDE_PC, SIDE_PARTITION})
    {
        PaneView *view = side == SIDE_PC ? m_local_view : m_fatx_view;
        PaneEvents &events = view->Events();
        events.changed = [this]() { UpdateButtons(); };
        events.activated = [this, side]() {
            if (m_active != side)
            {
                Activate(side);
            }
        };
        events.run = [this](int id) { Run(id); };
        events.context_menu = [this]() { ShowContextMenu(); };
        events.dropped_from_other = [this, side]() { DroppedFromOther(side); };
    }
    // Only the partition's side takes files from other programs
    m_fatx_view->Events().dropped_files = [this](const std::vector<fs::path> &paths) {
        Import(paths);
        m_sync();
    };
    resize(1040, 660);
}

QAction *FileBrowser::AddAction(QMenu *menu, int id, const QString &text, const QList<QKeySequence> &keys)
{
    QAction *action = menu->addAction(text);
    action->setShortcuts(keys);
    action->setShortcutContext(Qt::WindowShortcut);
    connect(action, &QAction::triggered, this, [this, id]() { Run(id); });
    m_actions[id] = action;
    return action;
}

void FileBrowser::CreateMenus()
{
    m_file_menu = menuBar()->addMenu("&File");
    AddAction(m_file_menu, ID_FILE_OPEN, "&Open\tEnter");
    AddAction(m_file_menu, ID_FILE_VIEW, "&View", {Qt::Key_F3});
    AddAction(m_file_menu, ID_FILE_EDIT, "&Edit in text editor", {Qt::Key_F4});
    m_file_menu->addSeparator();
    AddAction(m_file_menu, ID_FILE_COPY, "&Copy to the other side", {Qt::Key_F5});
    AddAction(m_file_menu, ID_FILE_MOVE, "&Move to the other side", {Qt::Key_F6});
    AddAction(m_file_menu, ID_FILE_RENAME, "Re&name...", {Qt::Key_F2});
    AddAction(m_file_menu, ID_FILE_NEW_FOLDER, "New &folder...", {Qt::Key_F7});
    AddAction(m_file_menu, ID_FILE_DELETE, "&Delete...", {Qt::Key_F8, Qt::Key_Delete});
    m_file_menu->addSeparator();
    AddAction(m_file_menu, ID_FILE_PROPERTIES, "P&roperties", {QKeySequence(Qt::ALT | Qt::Key_Return)});
    AddAction(m_file_menu, ID_VOLUME_LABEL, "Volume &label...");
    m_file_menu->addSeparator();
    QAction *close_action = m_file_menu->addAction("Close");
    close_action->setShortcut(Qt::Key_Escape);
    connect(close_action, &QAction::triggered, this, &QWidget::close);

    QMenu *mark = menuBar()->addMenu("&Mark");
    AddAction(mark, ID_MARK_ALL, "Select &all", {QKeySequence(Qt::CTRL | Qt::Key_A)});
    AddAction(mark, ID_MARK_NONE, "&Deselect all", {QKeySequence(Qt::CTRL | Qt::Key_D)});
    AddAction(mark, ID_MARK_INVERT, "&Invert selection", {QKeySequence(Qt::CTRL | Qt::Key_I)});
    AddAction(mark, ID_MARK_PATTERN, "Select by &pattern...", {QKeySequence(Qt::CTRL | Qt::Key_M)});

    QMenu *go = menuBar()->addMenu("&Go");
    AddAction(go, ID_GO_UP, "&Up\tBackspace");
    AddAction(go, ID_GO_ROOT, "&Root", {QKeySequence(Qt::CTRL | Qt::Key_Backspace)});
    AddAction(go, ID_GO_FOLDER, "PC &folder...", {QKeySequence(Qt::CTRL | Qt::Key_L)});
    AddAction(go, ID_GO_REFRESH, "Re&fresh", {QKeySequence(Qt::CTRL | Qt::Key_R)});
    AddAction(go, ID_GO_EXPLORER, "Open in the file &manager");
    AddAction(go, ID_GO_OTHER_PANE, "&Other pane\tTab");

    for (QMenu *menu : {m_file_menu, mark, go})
    {
        connect(menu, &QMenu::aboutToShow, this, [this]() { UpdateButtons(); });
    }
}

void FileBrowser::Open(const Source &src, const Part &part)
{
    m_fatx.Open(src, part);
    if (!m_local_read)
    {
        m_local_read = true;
        m_local.Refresh();
    }
    setWindowTitle(qstr("Files: PC and " + partition_name(m_fatx.Partition().index)));
    m_local_view->Update();
    m_fatx_view->Update();
    show();
    if (isMinimized())
    {
        showNormal();
    }
    raise();
    activateWindow();
    m_fatx_view->List()->setFocus();
    Activate(SIDE_PARTITION);
}

void FileBrowser::CatchUp(const Workspace &workspace)
{
    if (!isVisible())
    {
        return;
    }
    if (!m_fatx.IsStillThere(workspace.src))
    {
        close();
        return;
    }
    m_fatx.Adopt(workspace.src);
    if (workspace.copies_to_pc != m_copies_to_pc_seen)
    {
        m_copies_to_pc_seen = workspace.copies_to_pc;
        m_local_view->Reload();
    }
    if (workspace.copies_to_fatx != m_copies_to_fatx_seen || workspace.times_read != m_times_read_seen)
    {
        m_times_read_seen = workspace.times_read;
        m_copies_to_fatx_seen = workspace.copies_to_fatx;
        m_fatx_view->Reload();
    }
    UpdateButtons();
}

void FileBrowser::closeEvent(QCloseEvent *event)
{
    event->accept();
    if (parentWidget() != nullptr)
    {
        parentWidget()->activateWindow();
    }
}

void FileBrowser::Activate(BrowserSide side)
{
    m_active = side;
    m_local_view->SetActive(side == SIDE_PC);
    m_fatx_view->SetActive(side == SIDE_PARTITION);
    UpdateButtons();
}

void FileBrowser::UpdateButtons()
{
    for (const auto &key : m_keys)
    {
        key.second->setEnabled(IsEnabled(key.first));
    }
    for (const auto &action : m_actions)
    {
        action.second->setEnabled(IsEnabled(action.first));
    }
}

// The File menu's commands, at the mouse
void FileBrowser::ShowContextMenu()
{
    UpdateButtons();
    m_file_menu->exec(QCursor::pos());
}

void FileBrowser::Run(int id)
{
    if (IsEnabled(id))
    {
        RunCommand(id);
    }
    if (isVisible())
    {
        Activate(m_active);
    }
    m_sync();
}

// Dragged from the other pane and dropped here: a copy
void FileBrowser::DroppedFromOther(BrowserSide onto)
{
    Activate(onto == SIDE_PC ? SIDE_PARTITION : SIDE_PC);
    Run(ID_FILE_COPY);
}

// ---- The commands

PaneView &FileBrowser::View() const
{
    return OnPc() ? *m_local_view : *m_fatx_view;
}

const BrowserPane &FileBrowser::Pane() const
{
    if (OnPc())
    {
        return m_local;
    }
    return m_fatx;
}

std::vector<int> FileBrowser::Selected() const
{
    return View().SelectedRows();
}

bool FileBrowser::OneFile() const
{
    const std::vector<int> rows = Selected();
    return rows.size() == 1 && Pane().Rows()[rows[0]].kind == PANE_ROW_FILE;
}

bool FileBrowser::PartitionWritable() const
{
    return m_fatx.Ready() && m_fatx.Src().Writable();
}

bool FileBrowser::IsEnabled(int id) const
{
    const BrowserState state = {OnPc(), m_local.AtDrives(), (int)Selected().size(), OneFile(), m_fatx.Ready(), PartitionWritable()};
    return browser_action_enabled(state, id);
}

void FileBrowser::RunCommand(int id)
{
    switch (id)
    {
    case ID_FILE_OPEN:
        OpenFocused();
        break;
    case ID_FILE_VIEW:
        ViewFile(Selected()[0]);
        break;
    case ID_FILE_EDIT:
        edit_as_text(this, m_local.PathOf(Selected()[0]));
        break;
    case ID_FILE_COPY:
        Copy(false);
        break;
    case ID_FILE_MOVE:
        Copy(true);
        break;
    case ID_FILE_RENAME:
        Rename();
        break;
    case ID_FILE_NEW_FOLDER:
        NewFolder();
        break;
    case ID_FILE_DELETE:
        Delete();
        break;
    case ID_FILE_PROPERTIES:
        Properties();
        break;
    case ID_MARK_ALL:
        View().SelectAll(true);
        break;
    case ID_MARK_NONE:
        View().SelectAll(false);
        break;
    case ID_MARK_INVERT:
        View().InvertSelection();
        break;
    case ID_MARK_PATTERN:
        SelectByPattern();
        break;
    case ID_GO_UP:
        View().Up();
        break;
    case ID_GO_ROOT:
        View().Root();
        break;
    case ID_GO_FOLDER:
        GoToFolder();
        break;
    case ID_GO_REFRESH:
        View().Reload();
        break;
    case ID_GO_EXPLORER:
        open_with_desktop(m_local.Folder());
        break;
    case ID_GO_OTHER_PANE:
        m_active = OnPc() ? SIDE_PARTITION : SIDE_PC;
        View().List()->setFocus();
        break;
    case ID_VOLUME_LABEL:
        Label();
        break;
    default:
        break;
    }
}

// A folder opens; a PC file opens with its program, a partition's is viewed
void FileBrowser::OpenFocused()
{
    const int file = View().OpenFocused();
    if (file < 0)
    {
        return;
    }
    if (OnPc())
    {
        open_with_desktop(m_local.PathOf(file));
    }
    else
    {
        ViewFile(file);
    }
}

// The viewer only reads: nothing it shows is run
void FileBrowser::ViewFile(int row)
{
    const std::string name = Pane().Rows()[row].label;
    std::vector<unsigned char> data;
    const bool read = OnPc() ? read_file_start(m_local.PathOf(row), &data) : m_fatx.ReadStart(m_fatx.Entry(row), VIEW_BYTES, &data);
    if (!read)
    {
        TellFailure("Couldn't read " + name + ".");
        return;
    }
    const bool cut = data.size() == VIEW_BYTES;
    show_view(this, name + (cut ? " (the first 64 KB)" : ""), preview_text(data));
}

std::vector<fs::path> FileBrowser::SelectedPaths() const
{
    std::vector<fs::path> paths;
    for (const int row : m_local_view->SelectedRows())
    {
        paths.push_back(m_local.PathOf(row));
    }
    return paths;
}

std::vector<FatxFolderEntry> FileBrowser::SelectedEntries() const
{
    std::vector<FatxFolderEntry> entries;
    for (const int row : m_fatx_view->SelectedRows())
    {
        entries.push_back(m_fatx.Entry(row));
    }
    return entries;
}

void FileBrowser::Copy(bool move)
{
    if (OnPc())
    {
        m_commands.Import(ImportRequest{m_fatx.Src(), m_fatx.Partition(), m_fatx.Here(), SelectedPaths(), move});
        return;
    }
    m_commands.Extract(ExtractRequest{m_fatx.Src(), m_fatx.Partition(), m_fatx.ToCopy(), m_local.Folder(), move});
}

void FileBrowser::Import(const std::vector<fs::path> &sources)
{
    if (PartitionWritable() && !sources.empty() && isEnabled())
    {
        m_commands.Import(ImportRequest{m_fatx.Src(), m_fatx.Partition(), m_fatx.Here(), sources});
    }
}

bool FileBrowser::AskName(const NameRule &rule, std::string *name)
{
    NameDialog dialog(rule, *name, this);
    if (dialog.exec() != QDialog::Accepted)
    {
        return false;
    }
    *name = dialog.Name();
    return true;
}

void FileBrowser::TellFailure(const std::string &what)
{
    m_commands.Tell("That didn't work", {what});
}

void FileBrowser::Rename()
{
    const int row = Selected()[0];
    if (!OnPc())
    {
        const FatxFolderEntry entry = m_fatx.Entry(row);
        std::string name = entry.name;
        if (AskName(FatxRenameRule(), &name) && name != entry.name)
        {
            m_commands.Rename(RenameRequest{m_fatx.Src(), m_fatx.Partition(), m_fatx.Here(), entry, name});
        }
        return;
    }
    const fs::path from = m_local.PathOf(row);
    std::string name = path_text(from.filename());
    if (!AskName(PcNameRule("Rename", "Rename"), &name))
    {
        return;
    }
    // Never over what's there
    const fs::path to = from.parent_path() / fs::u8path(name);
    std::error_code error;
    if (fs::exists(fs::symlink_status(to, error)) || (fs::rename(from, to, error), error))
    {
        TellFailure("Couldn't rename it: is something of that name already there, or can't the folder be written to?");
        return;
    }
    m_local.Refresh();
    m_local_view->Update(name);
}

void FileBrowser::NewFolder()
{
    std::string name;
    if (!OnPc())
    {
        if (AskName(FolderNameRule(), &name))
        {
            m_commands.NewFolder(NewFolderRequest{m_fatx.Src(), m_fatx.Partition(), m_fatx.Here(), name});
        }
        return;
    }
    if (!AskName(PcNameRule("New folder", "Make"), &name))
    {
        return;
    }
    std::error_code error;
    if (!fs::create_directory(m_local.Folder() / fs::u8path(name), error))
    {
        TellFailure("Couldn't make the folder.");
        return;
    }
    m_local.Refresh();
    m_local_view->Update(name);
}

void FileBrowser::Delete()
{
    if (!OnPc())
    {
        m_commands.AskDelete(DeleteRequest{m_fatx.Src(), m_fatx.Partition(), SelectedEntries(), m_fatx.ClusterBytes()});
        return;
    }
    const std::vector<fs::path> paths = SelectedPaths();
    const std::string what = paths.size() == 1 ? path_text(paths[0].filename()) : format("%u items", (unsigned int)paths.size());
    m_commands.Ask(DialogText{"Delete", {"Move " + what + " to " + TRASH_NAME + "?"}, "Delete"}, std::make_unique<RecycleAction>(m_commands, paths));
}

void FileBrowser::Properties()
{
    if (OnPc())
    {
        const fs::path path = m_local.PathOf(Selected()[0]);
        m_commands.Tell(path_text(path.filename()), describe_pc_file(path));
        return;
    }
    const FatxFolderEntry entry = m_fatx.Entry(Selected()[0]);
    m_commands.Tell(entry.name, m_fatx.Describe(entry));
}

void FileBrowser::SelectByPattern()
{
    std::string pattern = "*.*";
    if (AskName(PatternRule(), &pattern))
    {
        View().SelectMatching(pattern);
    }
}

void FileBrowser::GoToFolder()
{
    const QString start = m_local.AtDrives() ? QString() : qpath_text(m_local.Folder());
    const QString folder = QFileDialog::getExistingDirectory(this, "PC folder", start);
    if (!folder.isEmpty())
    {
        m_local.GoTo(qpath(folder));
        m_local_view->Update();
    }
}

void FileBrowser::Label()
{
    std::string label = m_fatx.Label();
    if (AskName(VolumeLabelRule(), &label))
    {
        m_commands.SetLabel(LabelRequest{m_fatx.Src(), m_fatx.Partition(), label});
    }
}

} // namespace fatxgui
