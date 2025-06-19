#define NOMINMAX
#include "browser_actions.hpp"

#include "browser_rules.hpp"
#include "dialogs.hpp"
#include "file_preview.hpp"
#include "resource.h"
#include "text.hpp"
#include "view_dialog.hpp"
#include "win_controls.hpp"
#include "windows_shell.hpp"

namespace fatxgui
{

namespace
{

const size_t VIEW_BYTES = 64 * 1024;

class RecycleAction : public DialogAction
{
  public:
    RecycleAction(Commands &commands, const std::vector<std::filesystem::path> &paths) : m_commands(commands), m_paths(paths)
    {
    }
    void Run() override
    {
        m_commands.RecycleOnPc(m_paths);
    }

  private:
    Commands &m_commands;
    const std::vector<std::filesystem::path> m_paths;
};

bool read_file_start(const std::filesystem::path &path, std::vector<unsigned char> *data)
{
    FILE *file = ::open_file(path, "rb"); // platform.hpp's, not the shell's open_file()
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

PaneView &BrowserActions::View() const
{
    return OnPc() ? m_panes.local_view : m_panes.fatx_view;
}

const BrowserPane &BrowserActions::Pane() const
{
    if (OnPc())
    {
        return m_panes.local;
    }
    return m_panes.fatx;
}

std::vector<int> BrowserActions::Selected() const
{
    return View().SelectedRows();
}

bool BrowserActions::OneFile() const
{
    const std::vector<int> rows = Selected();
    return rows.size() == 1 && Pane().Rows()[rows[0]].kind == PANE_ROW_FILE;
}

bool BrowserActions::PartitionWritable() const
{
    return m_panes.fatx.Ready() && m_panes.fatx.Src().Writable();
}

bool BrowserActions::IsEnabled(int id) const
{
    const BrowserState state = {OnPc(), m_panes.local.AtDrives(), (int)Selected().size(), OneFile(), m_panes.fatx.Ready(), PartitionWritable()};
    return browser_action_enabled(state, id);
}

void BrowserActions::Run(int id)
{
    if (!IsEnabled(id))
    {
        return;
    }
    if (id <= ID_FILE_PROPERTIES)
    {
        RunFileCommand(id);
    }
    else
    {
        RunViewCommand(id);
    }
}

void BrowserActions::RunFileCommand(int id)
{
    switch (id)
    {
    case ID_FILE_OPEN:
        Open();
        break;
    case ID_FILE_VIEW:
        ViewFile(Selected()[0]);
        break;
    case ID_FILE_EDIT:
        edit_in_notepad(m_window, m_panes.local.PathOf(Selected()[0]));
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
    }
}

// Marking, moving around and the volume label
void BrowserActions::RunViewCommand(int id)
{
    switch (id)
    {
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
        open_file(m_window, m_panes.local.Folder());
        break;
    case ID_GO_OTHER_PANE:
        OtherPane();
        break;
    case ID_VOLUME_LABEL:
        Label();
        break;
    }
}

// A folder opens; a PC file opens with its program, a partition's is viewed
void BrowserActions::Open()
{
    const int file = View().OpenFocused();
    if (file < 0)
    {
        return;
    }
    if (OnPc())
    {
        open_file(m_window, m_panes.local.PathOf(file));
    }
    else
    {
        ViewFile(file);
    }
}

// The viewer only reads: nothing it shows is run
void BrowserActions::ViewFile(int row)
{
    const std::string name = Pane().Rows()[row].label;
    std::vector<unsigned char> data;
    const bool read =
        OnPc() ? read_file_start(m_panes.local.PathOf(row), &data) : m_panes.fatx.ReadStart(m_panes.fatx.Entry(row), VIEW_BYTES, &data);
    if (!read)
    {
        TellFailure("Couldn't read " + name + ".");
        return;
    }
    const bool cut = data.size() == VIEW_BYTES;
    ViewDialog dialog(name + (cut ? " (the first 64 KB)" : ""), preview_text(data));
    const DisabledWhile main_window(m_main);
    dialog.Show(m_window, IDD_VIEW);
}

std::vector<std::filesystem::path> BrowserActions::SelectedPaths() const
{
    std::vector<std::filesystem::path> paths;
    for (const int row : m_panes.local_view.SelectedRows())
    {
        paths.push_back(m_panes.local.PathOf(row));
    }
    return paths;
}

std::vector<FatxFolderEntry> BrowserActions::SelectedEntries() const
{
    std::vector<FatxFolderEntry> entries;
    for (const int row : m_panes.fatx_view.SelectedRows())
    {
        entries.push_back(m_panes.fatx.Entry(row));
    }
    return entries;
}

void BrowserActions::Copy(bool move)
{
    const FatxPane &fatx = m_panes.fatx;
    if (OnPc())
    {
        m_commands.Import(ImportRequest{fatx.Src(), fatx.Partition(), fatx.Here(), SelectedPaths(), move});
        return;
    }
    m_commands.Extract(ExtractRequest{fatx.Src(), fatx.Partition(), fatx.ToCopy(), fs::path(m_panes.local.Folder()), move});
}

void BrowserActions::Import(const std::vector<std::filesystem::path> &sources)
{
    const FatxPane &fatx = m_panes.fatx;
    if (PartitionWritable() && !sources.empty())
    {
        m_commands.Import(ImportRequest{fatx.Src(), fatx.Partition(), fatx.Here(), sources});
    }
}

bool BrowserActions::AskName(const NameRule &rule, std::string *name)
{
    NameDialog dialog(rule, *name);
    const DisabledWhile main_window(m_main);
    if (dialog.Show(m_window, IDD_NAME) != IDOK)
    {
        return false;
    }
    *name = dialog.Name();
    return true;
}

void BrowserActions::TellFailure(const std::string &what)
{
    m_commands.Tell("That didn't work", {what});
}

void BrowserActions::Rename()
{
    const int row = Selected()[0];
    if (OnPc())
    {
        RenameOnPc(row);
    }
    else
    {
        RenameOnPartition(row);
    }
}

void BrowserActions::RenameOnPc(int row)
{
    const std::filesystem::path from = m_panes.local.PathOf(row);
    std::string name = path_text(from.filename());
    if (!AskName(PcNameRule("Rename", "Rename"), &name))
    {
        return;
    }
    // MoveFileW never replaces what's there
    if (!MoveFileW(from.c_str(), (from.parent_path() / wide(name)).c_str()))
    {
        TellFailure("Couldn't rename it: is something of that name already there, or the file in use?");
        return;
    }
    m_panes.local.Refresh();
    m_panes.local_view.Update(name);
}

void BrowserActions::RenameOnPartition(int row)
{
    const FatxPane &fatx = m_panes.fatx;
    const FatxFolderEntry entry = fatx.Entry(row);
    std::string name = entry.name;
    if (AskName(FatxRenameRule(), &name) && name != entry.name)
    {
        m_commands.Rename(RenameRequest{fatx.Src(), fatx.Partition(), fatx.Here(), entry, name});
    }
}

void BrowserActions::NewFolder()
{
    if (OnPc())
    {
        NewFolderOnPc();
        return;
    }
    std::string name;
    const FatxPane &fatx = m_panes.fatx;
    if (AskName(FolderNameRule(), &name))
    {
        m_commands.NewFolder(NewFolderRequest{fatx.Src(), fatx.Partition(), fatx.Here(), name});
    }
}

void BrowserActions::NewFolderOnPc()
{
    std::string name;
    if (!AskName(PcNameRule("New folder", "Make"), &name))
    {
        return;
    }
    if (!CreateDirectoryW((fs::path(m_panes.local.Folder()) / wide(name)).c_str(), nullptr))
    {
        TellFailure("Couldn't make the folder.");
        return;
    }
    m_panes.local.Refresh();
    m_panes.local_view.Update(name);
}

void BrowserActions::Delete()
{
    if (OnPc())
    {
        DeleteOnPc();
        return;
    }
    const FatxPane &fatx = m_panes.fatx;
    m_commands.AskDelete(DeleteRequest{fatx.Src(), fatx.Partition(), SelectedEntries(), fatx.ClusterBytes()});
}

void BrowserActions::DeleteOnPc()
{
    const std::vector<std::filesystem::path> paths = SelectedPaths();
    const std::string what = paths.size() == 1 ? path_text(paths[0].filename()) : format("%u items", (unsigned int)paths.size());
    m_commands.Ask(DialogText{"Delete", {"Move " + what + " to " + TRASH_NAME + "?"}, "Delete"}, std::make_unique<RecycleAction>(m_commands, paths));
}

void BrowserActions::Properties()
{
    if (OnPc())
    {
        show_properties(m_window, m_panes.local.PathOf(Selected()[0]));
        return;
    }
    const FatxFolderEntry entry = m_panes.fatx.Entry(Selected()[0]);
    m_commands.Tell(entry.name, m_panes.fatx.Describe(entry));
}

void BrowserActions::SelectByPattern()
{
    std::string pattern = "*.*";
    if (AskName(PatternRule(), &pattern))
    {
        View().SelectMatching(wide(pattern));
    }
}

void BrowserActions::GoToFolder()
{
    std::wstring folder;
    const DisabledWhile main_window(m_main);
    if (pick_folder(m_window, &folder))
    {
        m_panes.local.GoTo(folder);
        m_panes.local_view.Update();
    }
}

void BrowserActions::OtherPane()
{
    m_active = OnPc() ? SIDE_PARTITION : SIDE_PC;
    SetFocus(View().List());
}

void BrowserActions::Label()
{
    const FatxPane &fatx = m_panes.fatx;
    std::string label = fatx.Label();
    if (AskName(VolumeLabelRule(), &label))
    {
        m_commands.SetLabel(LabelRequest{fatx.Src(), fatx.Partition(), label});
    }
}

} // namespace fatxgui
