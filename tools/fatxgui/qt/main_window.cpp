// The main window, see main_window.hpp

#include "main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QSplitter>
#include <QTextEdit>
#include <QTimer>
#include <QToolTip>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include "desktop.hpp"
#include "file_browser.hpp"
#include "part_actions.hpp"
#include "platform.hpp"
#include "qt_dialogs.hpp"
#include "qt_util.hpp"
#include "resource.h"
#include "text.hpp"

namespace fatxgui
{

const char APP_TITLE[] = "XBpartitioner FATX tools";

namespace
{

const int PROGRESS_INTERVAL_MS = 100;
const int USAGE_STEPS = 1000;
const int STATE_COLUMN = 3;
const uint32_t CLUSTER_KB[] = {16, 32, 64, 128, 256, 512, 1024};
const char IMAGE_FILTER[] = "Images (*.img *.bin *.raw);;All files (*)";

struct ActionButton
{
    int id;
    const char *text;
};
const ActionButton ACTION_BUTTONS[] = {{ID_PART_CHECK, "Check"},
                                       {ID_PART_BROWSE, "Browse files"},
                                       {ID_PART_REPAIR, "Repair..."},
                                       {ID_PART_RESIZE, "Resize..."},
                                       {ID_PART_DEFRAGMENT, "Defragment..."},
                                       {ID_PART_FINISH_RESIZE, "Finish resize"}};

const QColor STANDARD_COLOR(70, 110, 160); // Standard partitions (1-5)
const QColor EXTENDED_COLOR(60, 130, 115); // Extended partitions (6-14)

// A menu item with a key, on every Qt 6 (the order of addAction's arguments changed)
template <typename Run> QAction *add_item(QMenu *menu, QObject *context, const QString &text, const QKeySequence &key, Run run)
{
    QAction *action = menu->addAction(text);
    action->setShortcut(key);
    QObject::connect(action, &QAction::triggered, context, run);
    return action;
}

std::string part_state(const Part &part)
{
    if (!part.fits)
    {
        return "past the end";
    }
    if (part.resizing)
    {
        return "interrupted resize";
    }
    if (!part.fatx)
    {
        return "not FATX";
    }
    if (!part.usage_ok)
    {
        return "FATX (unreadable FAT)";
    }
    return format("FATX, %u KB clusters", part.usage.cluster_bytes / 1024);
}

std::vector<std::string> part_cells(const Part &part)
{
    return {partition_name(part.index),
            size_text(part.start * HDD_SECTOR_SIZE),
            size_text(part.sectors * HDD_SECTOR_SIZE),
            part_state(part),
            part.usage_ok ? size_text(part.usage.used_clusters * part.usage.cluster_bytes) : std::string()};
}

std::string interrupted_text(const Part &part, bool can_finish)
{
    std::string text = "A resize or cluster size change was interrupted.";
    if (part.resize_new != 0)
    {
        text = "A resize from " + megabytes_text(part.resize_old) + " to " + megabytes_text(part.resize_new) + " was interrupted.";
    }
    return text + (can_finish ? " It can't be used until it's finished."
                              : " Finish it with the tool that started it: this drive has no partition table.");
}

std::string summary_of(const Part &part)
{
    std::string text = size_text(part.sectors * HDD_SECTOR_SIZE) + " at " + size_text(part.start * HDD_SECTOR_SIZE);
    if (part.usage_ok)
    {
        text = size_text(part.usage.used_clusters * part.usage.cluster_bytes) + " used of " + text +
               format(", %u KB clusters", part.usage.cluster_bytes / 1024);
    }
    return text;
}

// What's wrong or can't be done, and how bad that is
std::pair<std::string, Tone> status_of(const Source &src, const Part &part)
{
    if (!part.fits)
    {
        return {std::string("It ends past the end of the ") + (src.type == Source::DRIVE ? "drive." : "image."), TONE_ERROR};
    }
    if (part.resizing)
    {
        return {interrupted_text(part, src.CanResize()), TONE_ERROR};
    }
    if (!part.fatx || !part.usage_ok)
    {
        return {"Resizing and cluster size changes need a FATX file system.", TONE_DIM};
    }
    if (!src.CanResize())
    {
        return {src.stock_layout ? "Can't be resized: the stock partitions have fixed places, and there's no partition table to hold a new size."
                                 : "Can't be resized: the FATX volume fills the drive, and there's no partition table to hold a new size.",
                TONE_DIM};
    }
    if (!src.CanRecluster())
    {
        return {"Changing the cluster size and defragmenting need an image of the drive: the new file system is built as a full copy first.",
                TONE_DIM};
    }
    return {"Resizing and cluster size changes keep the data. Check shows how fragmented the partition is.", TONE_DIM};
}

} // namespace

// ---- The disk map: the partitions as they lie on the disk

class DiskMap : public QWidget
{
  public:
    DiskMap(Workspace &workspace, std::function<void(int part, bool right)> clicked) : m_workspace(workspace), m_clicked(std::move(clicked))
    {
        setFixedHeight(36);
        setMouseTracking(true);
    }

  protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), palette().color(QPalette::Mid)); // Free space
        const std::vector<QRect> segments = Segments();
        for (int i = 0; i < (int)segments.size(); i++)
        {
            const Part &part = m_workspace.src.parts[i];
            const bool selected = i == m_workspace.selected;
            const QColor color = selected ? palette().color(QPalette::Highlight)
                                          : (part.index >= 0 && part.index < XBOX_STANDARD_PARTITION_COUNT ? STANDARD_COLOR : EXTENDED_COLOR);
            painter.fillRect(segments[i], color);
            const QString label = part.index < 0 ? QString("FATX") : QString(QChar(partition_letter(part.index)));
            if (segments[i].width() > painter.fontMetrics().horizontalAdvance(label) + 6)
            {
                painter.setPen(selected ? palette().color(QPalette::HighlightedText) : QColor(Qt::white));
                painter.drawText(segments[i], Qt::AlignCenter, label);
            }
        }
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        const int part = At(event->pos());
        if (part >= 0 && (event->button() == Qt::LeftButton || event->button() == Qt::RightButton))
        {
            m_clicked(part, event->button() == Qt::RightButton);
        }
    }

    bool event(QEvent *event) override
    {
        if (event->type() == QEvent::ToolTip)
        {
            QHelpEvent *help = static_cast<QHelpEvent *>(event);
            const int part = At(help->pos());
            if (part >= 0)
            {
                const Part &shown = m_workspace.src.parts[part];
                QToolTip::showText(help->globalPos(), qstr(partition_name(shown.index) + "\n" + size_text(shown.sectors * HDD_SECTOR_SIZE)), this);
            }
            else
            {
                QToolTip::hideText();
            }
            return true;
        }
        return QWidget::event(event);
    }

  private:
    std::vector<QRect> Segments() const
    {
        const Source &src = m_workspace.src;
        const double total = (double)(src.bytes / HDD_SECTOR_SIZE);
        std::vector<QRect> segments;
        for (const Part &part : src.parts)
        {
            if (total <= 0)
            {
                break;
            }
            const int left = (int)(part.start / total * width());
            int right = (int)((part.start + part.sectors) / total * width());
            right = std::min(std::max(right, left + 3), width());
            segments.push_back(QRect(QPoint(left, 2), QPoint(right - 2, height() - 3)));
        }
        return segments;
    }

    int At(const QPoint &at) const
    {
        const std::vector<QRect> segments = Segments();
        for (int i = 0; i < (int)segments.size(); i++)
        {
            if (segments[i].contains(at))
            {
                return i;
            }
        }
        return -1;
    }

    Workspace &m_workspace;
    const std::function<void(int, bool)> m_clicked;
};

// ---- The progress window: over the others while a job runs

class ProgressDialog : public QDialog
{
  public:
    explicit ProgressDialog(MainWindow *owner) : QDialog(owner), m_owner(owner)
    {
        setWindowModality(Qt::ApplicationModal);
        QVBoxLayout *layout = new QVBoxLayout(this);
        m_stage = new QLabel;
        m_stage->setWordWrap(true);
        m_stage->setTextFormat(Qt::PlainText);
        m_bar = new QProgressBar;
        m_bar->setTextVisible(false);
        m_transfer = new QLabel;
        m_warning = new QLabel;
        m_warning->setWordWrap(true);
        set_tone(m_warning, TONE_WARN);
        m_cancel = new QPushButton("Cancel");
        m_cancel->setAutoDefault(false);
        layout->addWidget(m_stage);
        layout->addWidget(m_bar);
        layout->addWidget(m_transfer);
        layout->addWidget(m_warning);
        QHBoxLayout *buttons = new QHBoxLayout;
        buttons->addStretch();
        buttons->addWidget(m_cancel);
        layout->addLayout(buttons);
        connect(m_cancel, &QPushButton::clicked, this, [this]() { m_owner->CancelJob(); });
        setMinimumWidth(460);
    }

    void Show(const JobStatus &status)
    {
        const QString title = qstr(status.title);
        if (windowTitle() != title || !isVisible()) // The next job of a chain
        {
            m_copy_started.invalidate();
            setWindowTitle(title);
        }
        m_stage->setText(status.cancelling ? QString("Cancelling...") : qstr(status.stage));
        QString warning;
        if (status.writes)
        {
            warning = status.close_refused ? "Writing: wait until this is done before closing." : "Writing: don't switch off or unplug anything.";
        }
        m_warning->setText(warning);
        m_cancel->setVisible(status.cancellable);
        m_cancel->setEnabled(!status.cancelling);
        if (status.total_bytes == 0)
        {
            m_copy_started.invalidate();
            m_transfer->clear();
        }
        else
        {
            if (!m_copy_started.isValid())
            {
                m_copy_started.start();
            }
            m_transfer->setText(qstr(transfer_text(status.done_bytes, status.total_bytes, m_copy_started.elapsed() / 1000.0)));
        }
        // A busy bar until the work reports how far it is
        if (status.percent < 0)
        {
            m_bar->setRange(0, 0);
        }
        else
        {
            m_bar->setRange(0, 100);
            m_bar->setValue(status.percent);
        }
        if (!isVisible())
        {
            show();
        }
    }

  protected:
    // Esc: as the Cancel button
    void reject() override
    {
        m_owner->CancelJob();
    }
    void closeEvent(QCloseEvent *event) override
    {
        event->ignore();
        m_owner->TryClose();
    }

  private:
    MainWindow *m_owner;
    QLabel *m_stage = nullptr;
    QProgressBar *m_bar = nullptr;
    QLabel *m_transfer = nullptr;
    QLabel *m_warning = nullptr;
    QPushButton *m_cancel = nullptr;
    QElapsedTimer m_copy_started;
};

// ---- The main window

MainWindow::MainWindow()
{
    setWindowTitle(APP_TITLE);
    setAcceptDrops(true);
    m_jobs = std::make_unique<JobRunner>([this]() { QMetaObject::invokeMethod(this, [this]() { Sync(); }, Qt::QueuedConnection); },
                                         [this](const std::string &why) { m_commands->JobFailed(why); });
    m_commands = std::make_unique<Commands>(CommandParts{m_log, *m_jobs, m_dialogs, m_workspace});
    m_browser = new FileBrowser(*m_commands, [this]() { QMetaObject::invokeMethod(this, [this]() { Sync(); }, Qt::QueuedConnection); }, this);

    QWidget *central = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(central);
    m_source = new QLabel;
    m_source->setTextFormat(Qt::PlainText);
    layout->addWidget(m_source);
    m_map = new DiskMap(m_workspace, [this](int part, bool right) {
        m_workspace.selected = part;
        UpdateSelection();
        if (right)
        {
            ShowPartMenu(QCursor::pos());
        }
    });
    layout->addWidget(m_map);

    QSplitter *split = new QSplitter(Qt::Vertical);
    QWidget *top = new QWidget;
    QVBoxLayout *top_layout = new QVBoxLayout(top);
    top_layout->setContentsMargins(0, 0, 0, 0);
    m_partitions = new QTreeWidget;
    m_partitions->setRootIsDecorated(false);
    m_partitions->setUniformRowHeights(true);
    m_partitions->setAllColumnsShowFocus(true);
    m_partitions->setHeaderLabels({"Partition", "Start", "Size", "File system", "Used"});
    for (int column : {1, 2, 4})
    {
        m_partitions->headerItem()->setTextAlignment(column, Qt::AlignRight | Qt::AlignVCenter);
    }
    m_partitions->header()->setStretchLastSection(false);
    m_partitions->header()->setSectionResizeMode(STATE_COLUMN, QHeaderView::Stretch);
    m_partitions->setColumnWidth(0, 180);
    m_partitions->setColumnWidth(1, 110);
    m_partitions->setColumnWidth(2, 110);
    m_partitions->setColumnWidth(4, 110);
    m_partitions->setContextMenuPolicy(Qt::CustomContextMenu);
    top_layout->addWidget(m_partitions, 1);
    top_layout->addWidget(CreateBanner());
    top_layout->addWidget(CreateSelectedPanel());
    split->addWidget(top);

    m_log_view = new QTextEdit;
    m_log_view->setReadOnly(true);
    m_log_view->setContextMenuPolicy(Qt::CustomContextMenu);
    split->addWidget(m_log_view);
    split->setStretchFactor(0, 72);
    split->setStretchFactor(1, 28);
    split->setChildrenCollapsible(false);
    layout->addWidget(split, 1);
    setCentralWidget(central);
    CreateMenus();

    connect(m_partitions, &QTreeWidget::itemSelectionChanged, this, [this]() {
        const QList<QTreeWidgetItem *> selected = m_partitions->selectedItems();
        if (m_updating_list || selected.isEmpty())
        {
            return;
        }
        const int row = m_partitions->indexOfTopLevelItem(selected.first());
        if (row >= 0 && row != m_workspace.selected)
        {
            m_workspace.selected = row;
            UpdateSelection();
        }
    });
    connect(m_partitions, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint &at) {
        if (m_partitions->itemAt(at) != nullptr)
        {
            ShowPartMenu(m_partitions->viewport()->mapToGlobal(at));
        }
    });
    connect(m_log_view, &QTextEdit::customContextMenuRequested, this, [this](const QPoint &at) {
        QMenu *menu = m_log_view->createStandardContextMenu();
        QAction *copy_all = new QAction("Copy the whole log", menu);
        connect(copy_all, &QAction::triggered, this, [this]() { QApplication::clipboard()->setText(m_log_view->toPlainText()); });
        menu->insertAction(menu->actions().value(1), copy_all);
        menu->exec(m_log_view->viewport()->mapToGlobal(at));
        delete menu;
    });

    m_progress = new ProgressDialog(this);
    m_progress_timer = new QTimer(this);
    m_progress_timer->setInterval(PROGRESS_INTERVAL_MS);
    connect(m_progress_timer, &QTimer::timeout, this, [this]() { Sync(); });

    resize(1000, 760);
    setMinimumSize(720, 600);
    m_log.Add(TONE_DIM, "Open a disk image, a partition image or an Xbox drive. Images are changed in place: work on a copy.");
    QTimer::singleShot(0, this, [this]() { Sync(); });
}

MainWindow::~MainWindow()
{
    m_jobs.reset();
}

void MainWindow::CreateMenus()
{
    QMenu *file = menuBar()->addMenu("&File");
    add_item(file, this, "&Open image...", QKeySequence(Qt::CTRL | Qt::Key_O), [this]() {
        PickImage();
        Sync();
    });
    add_item(file, this, "Open &drive...", QKeySequence(Qt::CTRL | Qt::Key_D), [this]() {
        PickDrive(m_open_drive);
        Sync();
    });
    add_item(file, this, "&Create image...", QKeySequence(Qt::CTRL | Qt::Key_N), [this]() {
        CreateImage();
        Sync();
    });
    m_reload = add_item(file, this, "&Reload", QKeySequence(Qt::Key_F5), [this]() {
        if (m_workspace.src.type != Source::NONE)
        {
            m_commands->Reload();
        }
        Sync();
    });
    file->addSeparator();
    add_item(file, this, "E&xit", QKeySequence(Qt::CTRL | Qt::Key_Q), [this]() { close(); });
    connect(file, &QMenu::aboutToShow, this, [this]() { m_reload->setEnabled(m_workspace.src.type != Source::NONE); });

    QMenu *drive = menuBar()->addMenu("&Drive");
    drive->addAction("&Format drive as FATX...", this, [this]() {
        PickDrive(m_format_fatx);
        Sync();
    });
    drive->addAction("Format as &Xbox hard drive...", this, [this]() {
        PickDrive(m_format_xbox);
        Sync();
    });

    m_part_menu = menuBar()->addMenu("&Partition");
    for (const ActionButton &button : ACTION_BUTTONS)
    {
        const int id = button.id;
        QAction *action = m_part_menu->addAction(QString(button.text).replace("Browse", "&Browse"), this, [this, id]() { RunPartAction(id); });
        action->setData(id);
    }
    connect(m_part_menu, &QMenu::aboutToShow, this, [this]() {
        for (QAction *action : m_part_menu->actions())
        {
            action->setEnabled(part_action_enabled(m_workspace, action->data().toInt()));
        }
    });
}

QWidget *MainWindow::CreateBanner()
{
    m_banner = new QWidget;
    QHBoxLayout *layout = new QHBoxLayout(m_banner);
    layout->setContentsMargins(0, 0, 0, 0);
    m_banner_text = new QLabel;
    m_banner_text->setWordWrap(true);
    m_banner_button = new QPushButton;
    layout->addWidget(m_banner_text, 1);
    layout->addWidget(m_banner_button);
    connect(m_banner_button, &QPushButton::clicked, this, [this]() {
        if (m_workspace.src.recluster_pending)
        {
            m_commands->ResumeRecluster();
        }
        else if (!m_workspace.trim.ready)
        {
            m_commands->FindTrim();
        }
        else
        {
            m_commands->AskTrim();
        }
        Sync();
    });
    return m_banner;
}

QWidget *MainWindow::CreateSelectedPanel()
{
    m_selected = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(m_selected);
    layout->setContentsMargins(0, 6, 0, 0);

    QHBoxLayout *summary = new QHBoxLayout;
    m_summary_title = new QLabel;
    QFont bold = m_summary_title->font();
    bold.setBold(true);
    m_summary_title->setFont(bold);
    m_summary_title->setMinimumWidth(150);
    m_usage = new QProgressBar;
    m_usage->setRange(0, USAGE_STEPS);
    m_usage->setTextVisible(false);
    m_usage->setFixedWidth(220);
    m_usage->setMaximumHeight(16);
    m_summary = new QLabel;
    summary->addWidget(m_summary_title);
    summary->addWidget(m_usage);
    summary->addSpacing(12);
    summary->addWidget(m_summary, 1);
    layout->addLayout(summary);

    m_status = new QLabel;
    m_status->setWordWrap(true);
    m_status->setMinimumHeight(m_status->fontMetrics().lineSpacing() * 2);
    m_status->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    layout->addWidget(m_status);

    QHBoxLayout *buttons = new QHBoxLayout;
    for (const ActionButton &button : ACTION_BUTTONS)
    {
        QPushButton *push = new QPushButton(button.text);
        const int id = button.id;
        connect(push, &QPushButton::clicked, this, [this, id]() { RunPartAction(id); });
        buttons->addWidget(push);
        m_action_buttons.push_back({id, push});
    }
    buttons->addStretch();
    layout->addLayout(buttons);

    QHBoxLayout *cluster = new QHBoxLayout;
    m_cluster_size = new QComboBox;
    for (uint32_t size : CLUSTER_KB)
    {
        m_cluster_size->addItem(QString("%1 KB").arg(size));
    }
    m_cluster_change = new QPushButton("Change...");
    cluster->addWidget(new QLabel("Cluster size:"));
    cluster->addWidget(m_cluster_size);
    cluster->addWidget(m_cluster_change);
    cluster->addStretch();
    layout->addLayout(cluster);

    connect(m_cluster_size, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() { UpdateClusterButton(); });
    connect(m_cluster_change, &QPushButton::clicked, this, [this]() { Recluster(); });
    return m_selected;
}

void MainWindow::OpenImage(const std::filesystem::path &path)
{
    // Not while something else is going on
    if (!m_jobs->Busy() && !m_dialogs.IsOpen() && QApplication::activeModalWidget() == nullptr)
    {
        m_commands->OpenImage(path);
        Sync();
    }
}

void MainWindow::PickImage()
{
    const QString path = QFileDialog::getOpenFileName(this, "Open image", QString(), IMAGE_FILTER);
    if (!path.isEmpty())
    {
        m_commands->OpenImage(qpath(path));
    }
}

void MainWindow::CreateImage()
{
    NewImageDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted)
    {
        m_commands->Make(dialog.Spec());
    }
}

void MainWindow::PickDrive(DriveChoice &choice)
{
    if (!is_root() && !m_root_explained)
    {
        if (!explain_root(this))
        {
            return;
        }
        m_root_explained = true;
    }
    m_drive_choice = &choice; // Sync shows it once the drives were looked at
    // Each time: drives come and go, and what's on them changes
    m_commands->ForgetDrives();
    m_commands->ScanDrives();
}

void MainWindow::ShowDriveDialog(DriveChoice &choice)
{
    DriveDialog dialog(choice, m_workspace.drives, this);
    const int result = dialog.exec();
    if (result == QDialog::Accepted)
    {
        choice.Choose(*m_commands, dialog.Picked());
    }
    else if (result == DriveDialog::LOOK_AGAIN)
    {
        PickDrive(choice);
    }
}

void MainWindow::RunPartAction(int id)
{
    if (!part_action_enabled(m_workspace, id))
    {
        return;
    }
    const Part part = *selected_part(m_workspace);
    switch (id)
    {
    case ID_PART_CHECK:
        m_commands->Check(part);
        break;
    case ID_PART_BROWSE:
        m_browser->Open(m_workspace.src, part);
        break;
    case ID_PART_REPAIR:
        m_commands->Repair(part);
        break;
    case ID_PART_RESIZE:
    {
        ResizeDialog dialog(part, this);
        if (dialog.exec() == QDialog::Accepted)
        {
            m_commands->AskResize(part, dialog.NewSectors(), dialog.Kind());
        }
        break;
    }
    case ID_PART_DEFRAGMENT:
        m_commands->Recluster(part, part.usage.cluster_bytes); // Rebuilt at the size it has
        break;
    case ID_PART_FINISH_RESIZE:
        m_commands->ResumeResize(part);
        break;
    }
    Sync();
}

void MainWindow::ShowPartMenu(const QPoint &at)
{
    const Part *part = selected_part(m_workspace);
    if (part == nullptr)
    {
        return;
    }
    QMenu menu(this);
    menu.addAction(qstr(partition_name(part->index)))->setEnabled(false);
    menu.addSeparator();
    for (const ActionButton &button : ACTION_BUTTONS)
    {
        const int id = button.id;
        menu.addAction(button.text, this, [this, id]() { RunPartAction(id); })->setEnabled(part_action_enabled(m_workspace, id));
    }
    menu.exec(at);
}

uint32_t MainWindow::ChosenClusterBytes() const
{
    const int chosen = m_cluster_size->currentIndex();
    return CLUSTER_KB[chosen < 0 ? 0 : chosen] * 1024;
}

// The size it has already can't be changed to: Defragment rebuilds at it
void MainWindow::UpdateClusterButton()
{
    const Part *part = selected_part(m_workspace);
    m_cluster_change->setEnabled(part != nullptr && part_action_enabled(m_workspace, ID_PART_DEFRAGMENT) &&
                                 ChosenClusterBytes() != part->usage.cluster_bytes);
}

void MainWindow::Recluster()
{
    const Part *part = selected_part(m_workspace);
    if (part != nullptr && part_action_enabled(m_workspace, ID_PART_DEFRAGMENT))
    {
        m_commands->Recluster(*part, ChosenClusterBytes());
    }
    Sync();
}

// ---- Keeping up

void MainWindow::Sync()
{
    if (m_syncing || m_closing) // A modal dialog's loop can bring us back here
    {
        return;
    }
    m_syncing = true;
    while (SyncStep())
    {
    }
    m_syncing = false;
}

void MainWindow::ShowProgress()
{
    m_progress->Show(m_jobs->Status());
    if (!m_progress_timer->isActive())
    {
        m_progress_timer->start();
    }
}

void MainWindow::HideProgress()
{
    m_progress_timer->stop();
    m_progress->hide();
}

bool MainWindow::SyncStep()
{
    if (m_jobs->CollectFinished())
    {
        return true; // It may have started the next one, or have something to say
    }
    UpdateLog();
    if (m_jobs->Busy())
    {
        ShowProgress();
        return false;
    }
    HideProgress();
    if (!m_workspace.to_recycle.empty())
    {
        RecyclePcFiles();
        return true;
    }
    UpdateViews();
    if (m_dialogs.IsOpen())
    {
        answer_dialog(this, m_dialogs);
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
    if (!trash_files(this, moved))
    {
        m_log.Add(TONE_WARN, "  Not all of it was moved to the trash.");
    }
    m_workspace.copies_to_pc++; // The browser reads the PC folder again
}

void MainWindow::UpdateLog()
{
    const std::vector<LogLine> lines = m_log.LinesFrom(m_log_shown);
    if (lines.empty())
    {
        return;
    }
    QTextCursor cursor(m_log_view->document());
    cursor.movePosition(QTextCursor::End);
    for (const LogLine &line : lines)
    {
        QTextCharFormat format;
        format.setForeground(tone_color(line.tone, m_log_view->palette()));
        format.setFontWeight(line.tone == TONE_TITLE ? QFont::Bold : QFont::Normal);
        if (m_log_shown > 0 || !m_log_view->document()->isEmpty())
        {
            cursor.insertBlock();
        }
        cursor.insertText(qstr(line.text), format);
        m_log_shown++;
    }
    m_log_view->verticalScrollBar()->setValue(m_log_view->verticalScrollBar()->maximum());
}

void MainWindow::UpdateViews()
{
    const Source &src = m_workspace.src;
    const bool open = src.type != Source::NONE;
    m_source->setText(open ? qstr(src.Kind() + ":  " + src.name) : QString("Nothing open. Drop an image on the window, or use the File menu."));
    setWindowTitle((open ? qstr(src.name) + " - " : QString()) + APP_TITLE);
    m_map->setVisible(src.HasPartitions());
    UpdateBanner();
    UpdateSelection();
    m_browser->CatchUp(m_workspace);
}

void MainWindow::UpdateBanner()
{
    const Source &src = m_workspace.src;
    const TrimPlan &trim = m_workspace.trim;
    m_banner->setVisible(src.recluster_pending || src.type == Source::DRIVE);
    bool enabled = true;
    if (src.recluster_pending)
    {
        m_banner_text->setText(
            qstr(format("A change to %u KB clusters didn't finish: the partition is unusable until it does.", src.plan.new_cluster_bytes / 1024)));
        m_banner_button->setText("Finish it");
    }
    else if (!trim.ready)
    {
        m_banner_text->setText("TRIM tells an SSD which space is unused.");
        m_banner_button->setText("Find free space to TRIM");
    }
    else
    {
        m_banner_text->setText(qstr(format("Free to trim: %s in %u ranges.", size_text(trim.bytes).c_str(), (unsigned)trim.ranges.size())));
        m_banner_button->setText("TRIM now...");
        enabled = trim.identified && trim.supported && !trim.ranges.empty();
    }
    set_tone(m_banner_text, src.recluster_pending ? TONE_ERROR : TONE_TEXT);
    m_banner_button->setEnabled(enabled);
}

void MainWindow::UpdateSelection()
{
    UpdatePartitions();
    m_map->update();
    UpdateSelectedPanel();
}

void MainWindow::UpdatePartitions()
{
    std::vector<std::vector<std::string>> cells;
    for (const Part &part : m_workspace.src.parts)
    {
        cells.push_back(part_cells(part));
    }
    m_updating_list = true;
    if (cells != m_partition_cells)
    {
        m_partition_cells = cells;
        m_partitions->clear();
        for (size_t row = 0; row < cells.size(); row++)
        {
            QTreeWidgetItem *item = new QTreeWidgetItem(m_partitions);
            for (int column = 0; column < (int)cells[row].size(); column++)
            {
                item->setText(column, qstr(cells[row][column]));
            }
            for (int column : {1, 2, 4})
            {
                item->setTextAlignment(column, Qt::AlignRight | Qt::AlignVCenter);
            }
            const Part &part = m_workspace.src.parts[row];
            if (part.resizing || !part.fits)
            {
                item->setForeground(STATE_COLUMN, tone_color(TONE_ERROR, m_partitions->palette()));
            }
        }
    }
    const int selected = m_workspace.selected;
    if (selected >= 0 && selected < m_partitions->topLevelItemCount() && m_partitions->currentItem() != m_partitions->topLevelItem(selected))
    {
        m_partitions->setCurrentItem(m_partitions->topLevelItem(selected));
        m_partitions->scrollToItem(m_partitions->topLevelItem(selected));
    }
    m_updating_list = false;
}

void MainWindow::UpdateSelectedPanel()
{
    const Part *part = selected_part(m_workspace);
    m_selected->setVisible(part != nullptr);
    if (part == nullptr)
    {
        return;
    }
    m_summary_title->setText(qstr(partition_name(part->index)));
    m_summary->setText(qstr(summary_of(*part)));
    m_usage->setVisible(part->usage_ok);
    const uint64_t total = part->sectors * HDD_SECTOR_SIZE;
    if (part->usage_ok && total != 0)
    {
        const double used = (double)(part->usage.used_clusters * part->usage.cluster_bytes);
        m_usage->setValue((int)(used / (double)total * USAGE_STEPS));
    }
    const std::pair<std::string, Tone> status = status_of(m_workspace.src, *part);
    m_status->setText(qstr(status.first));
    set_tone(m_status, status.second);
    for (const auto &button : m_action_buttons)
    {
        button.second->setEnabled(part_action_enabled(m_workspace, button.first));
        if (button.first == ID_PART_FINISH_RESIZE)
        {
            button.second->setVisible(part->resizing);
        }
    }
    m_cluster_size->setEnabled(part_action_enabled(m_workspace, ID_PART_DEFRAGMENT));
    UpdateClusterButton();
}

// ---- Closing, and images dropped on the window

void MainWindow::CancelJob()
{
    m_jobs->Cancel();
    Sync();
}

void MainWindow::TryClose()
{
    close();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!m_jobs->CanClose())
    {
        event->ignore();
        Sync(); // The progress window says why not
        return;
    }
    m_jobs->Cancel(); // A copy to the PC would otherwise run on
    m_closing = true;
    HideProgress();
    m_browser->close();
    event->accept();
    QApplication::quit();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls() && !m_jobs->Busy())
    {
        event->acceptProposedAction();
    }
}

void MainWindow::dropEvent(QDropEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty() && urls.first().isLocalFile())
    {
        event->acceptProposedAction();
        const std::filesystem::path path = qpath(urls.first().toLocalFile());
        // After the drop has finished: opening may ask something
        QTimer::singleShot(0, this, [this, path]() { OpenImage(path); });
    }
}

} // namespace fatxgui
