// See desktop.hpp

#include "desktop.hpp"

#include <QDesktopServices>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QMimeDatabase>
#include <QProcess>
#include <QUrl>

#include <sys/stat.h>
#include <unistd.h>

#include "platform.hpp"
#include "qt_util.hpp"
#include "text.hpp"

namespace fatxgui
{

namespace fs = std::filesystem;

namespace
{

QUrl url_of(const fs::path &path)
{
    return QUrl::fromLocalFile(qpath_text(path));
}

// "rwxr-xr-x"
std::string permissions_text(fs::perms perms)
{
    const fs::perms bits[] = {fs::perms::owner_read, fs::perms::owner_write, fs::perms::owner_exec, fs::perms::group_read, fs::perms::group_write,
                              fs::perms::group_exec, fs::perms::others_read, fs::perms::others_write, fs::perms::others_exec};
    const char letters[] = "rwxrwxrwx";
    std::string text;
    for (int i = 0; i < 9; i++)
    {
        text += (perms & bits[i]) != fs::perms::none ? letters[i] : '-';
    }
    return text;
}

// Everything in a folder, the folders in it included
void add_folder_size(const fs::path &folder, uint64_t *bytes, uint64_t *files, uint64_t *folders)
{
    std::error_code error;
    for (fs::recursive_directory_iterator item(folder, fs::directory_options::skip_permission_denied, error), end; !error && item != end;
         item.increment(error))
    {
        std::error_code ignored;
        if (item->is_symlink(ignored))
        {
            (*files)++;
            continue;
        }
        if (item->is_directory(ignored))
        {
            (*folders)++;
        }
        else
        {
            (*files)++;
            *bytes += item->is_regular_file(ignored) ? item->file_size(ignored) : 0;
        }
    }
}

} // namespace

bool trash_files(QWidget *owner, const std::vector<fs::path> &paths)
{
    std::vector<fs::path> left;
    for (const fs::path &path : paths)
    {
        if (!QFile::moveToTrash(qpath_text(path)))
        {
            left.push_back(path);
        }
    }
    if (left.empty())
    {
        return true;
    }
    QString names;
    for (size_t i = 0; i < left.size() && i < 10; i++)
    {
        names += "\n" + qpath_text(left[i]);
    }
    if (left.size() > 10)
    {
        names += QString("\n...and %1 more").arg(left.size() - 10);
    }
    QMessageBox box(QMessageBox::Warning, APP_TITLE, "These can't go to the trash. Delete them for good?", QMessageBox::Cancel, owner);
    box.setInformativeText(names.mid(1));
    QPushButton *remove = box.addButton("Delete for good", QMessageBox::DestructiveRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() != (QAbstractButton *)remove)
    {
        return false;
    }
    bool all = true;
    for (const fs::path &path : left)
    {
        std::error_code error;
        fs::remove_all(path, error);
        all = all && !error;
    }
    return all;
}

void open_with_desktop(const fs::path &path)
{
    QDesktopServices::openUrl(url_of(path));
}

void edit_as_text(QWidget *owner, const fs::path &path)
{
    // The desktop's program for text/plain, also for files that aren't
    QProcess query;
    query.start("xdg-mime", {"query", "default", "text/plain"});
    QString desktop;
    if (query.waitForFinished(3000) && query.exitCode() == 0)
    {
        desktop = QString::fromUtf8(query.readAllStandardOutput()).trimmed();
    }
    if (desktop.endsWith(".desktop"))
    {
        desktop.chop(8);
    }
    if (!desktop.isEmpty() && QProcess::startDetached("gtk-launch", {desktop, qpath_text(path)}))
    {
        return;
    }
    const char *editor = getenv("VISUAL");
    if (editor == nullptr)
    {
        editor = getenv("EDITOR");
    }
    if (editor != nullptr && QProcess::startDetached(editor, {qpath_text(path)}))
    {
        return;
    }
    if (!QDesktopServices::openUrl(url_of(path)))
    {
        QMessageBox::warning(owner, APP_TITLE, "No text editor was found for " + qpath_text(path.filename()) + ".");
    }
}

std::vector<std::string> describe_pc_file(const fs::path &path)
{
    std::vector<std::string> lines;
    std::error_code error;
    const fs::file_status status = fs::symlink_status(path, error);
    lines.push_back("Where: " + path_text(path.parent_path()));
    if (fs::is_symlink(status))
    {
        lines.push_back("Link to: " + path_text(fs::read_symlink(path, error)));
    }
    if (fs::is_directory(path, error))
    {
        uint64_t bytes = 0, files = 0, folders = 0;
        add_folder_size(path, &bytes, &files, &folders);
        lines.push_back("Folder");
        lines.push_back("Holds: " + format("%" U64_FORMAT " files, %" U64_FORMAT " folders, ", files, folders) + size_text(bytes));
    }
    else
    {
        const QMimeType type = QMimeDatabase().mimeTypeForFile(qpath_text(path));
        lines.push_back("Type: " + ustr(type.comment()) + " (" + ustr(type.name()) + ")");
        const uint64_t size = fs::file_size(path, error);
        lines.push_back("Size: " + size_text(error ? 0 : size) + format(" (%" U64_FORMAT " bytes)", error ? (uint64_t)0 : size));
    }
    const QFileInfo info(qpath_text(path));
    lines.push_back("Modified: " + ustr(info.lastModified().toString("yyyy-MM-dd HH:mm:ss")));
    lines.push_back("Owner: " + ustr(info.owner()) + ", group " + ustr(info.group()) + ", " + permissions_text(status.permissions()));
    return lines;
}

bool is_root()
{
    return geteuid() == 0;
}

bool explain_root(QWidget *owner)
{
    QMessageBox box(QMessageBox::Information, APP_TITLE, "Reading drives needs root rights.", QMessageBox::Cancel, owner);
    box.setInformativeText("Start fatxgui as root to see every drive, for example with: sudo -E fatxgui\n\n"
                           "A user in the disk group can read most drives without it: only the drives this user can read are listed.");
    QPushButton *anyway = box.addButton("Look anyway", QMessageBox::AcceptRole);
    box.setDefaultButton(anyway);
    box.exec();
    return box.clickedButton() == (QAbstractButton *)anyway;
}

} // namespace fatxgui
