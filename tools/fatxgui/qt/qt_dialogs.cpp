// See qt_dialogs.hpp

#include "qt_dialogs.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFontDatabase>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

#include "drive_survey.hpp"
#include "qt_util.hpp"
#include "text.hpp"
#include "xbox_layouts.hpp"

namespace fatxgui
{

namespace
{

const double SECTORS_PER_MB = 2048.0;
const double MAX_HDD_GB = 16.0 * 1024.0;

const char HDD_DESCRIPTION[] = "A whole hard drive: an Xbox partition table and an empty FATX file system on every partition, "
                               "like Format Xbox HDD. The file only takes the space that's written.";
const char MEMORY_UNIT_DESCRIPTION[] = "One FATX volume with 16 KB clusters and no partition table, as the Xbox formats a memory unit. "
                                       "A real memory unit holds 8 MB; USB sticks used as one go up to 4 GB here.";
const char IMAGE_FILTER[] = "Images (*.img *.bin *.raw);;All files (*)";

double clamped(double value, double low, double high)
{
    return std::max(low, std::min(value, high));
}

QLabel *wrapping_label(const QString &text = QString())
{
    QLabel *label = new QLabel(text);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    return label;
}

void fill_layouts(QComboBox *combo, int selected)
{
    for (const char *layout : XBOX_LAYOUT_NAMES)
    {
        combo->addItem(layout);
    }
    combo->setCurrentIndex(selected);
}

} // namespace

// ---- Confirmations and messages

void answer_dialog(QWidget *owner, Dialogs &dialogs)
{
    const DialogText text = dialogs.Text(); // Answering may replace it
    const bool asks = !text.button.empty();
    QMessageBox box(asks ? QMessageBox::Warning : QMessageBox::Information, APP_TITLE, qstr(text.title), QMessageBox::NoButton, owner);
    box.setInformativeText(joined(text.lines));
    QPushButton *first = nullptr;
    QPushButton *second = nullptr;
    if (asks)
    {
        first = box.addButton(qstr(text.button), QMessageBox::AcceptRole);
        if (!text.second_button.empty())
        {
            second = box.addButton(qstr(text.second_button), QMessageBox::AcceptRole);
        }
        box.setDefaultButton(box.addButton(QMessageBox::Cancel)); // Enter never writes
    }
    else
    {
        box.addButton(QMessageBox::Ok);
    }
    box.exec();
    QAbstractButton *chosen = box.clickedButton();
    dialogs.Answer(chosen != nullptr && chosen == first ? 1 : (chosen != nullptr && chosen == second ? 2 : 0));
}

// ---- Resize

ResizeDialog::ResizeDialog(const Part &part, QWidget *owner) : QDialog(owner), m_part(part)
{
    setWindowTitle(qstr("Resize " + partition_name(m_part.index)));
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(wrapping_label(qstr(format("Now %s, %s used, %u KB clusters.",
                                                 megabytes_text(m_part.sectors).c_str(),
                                                 size_text(m_part.usage.used_clusters * m_part.usage.cluster_bytes).c_str(),
                                                 m_part.usage.cluster_bytes / 1024))));

    QHBoxLayout *size_row = new QHBoxLayout;
    QLabel *size_label = new QLabel("&New size (MB):");
    m_size = new QLineEdit;
    size_label->setBuddy(m_size);
    size_row->addWidget(size_label);
    size_row->addWidget(m_size);
    if (m_part.index >= 0)
    {
        size_row->addWidget(new QLabel(qstr("up to " + megabytes_text(m_part.max_sectors))));
    }
    size_row->addStretch();
    layout->addLayout(size_row);

    m_verdict = wrapping_label();
    layout->addWidget(m_verdict);

    QHBoxLayout *nearest_row = new QHBoxLayout;
    m_nearest = new QLabel("Nearest sizes that keep it:");
    m_below = new QPushButton;
    m_above = new QPushButton;
    m_below->setAutoDefault(false);
    m_above->setAutoDefault(false);
    nearest_row->addWidget(m_nearest);
    nearest_row->addWidget(m_below);
    nearest_row->addWidget(m_above);
    nearest_row->addStretch();
    layout->addLayout(nearest_row);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    m_ok = buttons->addButton("Resize...", QDialogButtonBox::AcceptRole);
    layout->addStretch();
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_ok, &QPushButton::clicked, this, [this]() {
        if (KeepsData())
        {
            accept();
        }
    });
    connect(m_below, &QPushButton::clicked, this, [this]() { UseSize(m_size_below); });
    connect(m_above, &QPushButton::clicked, this, [this]() { UseSize(m_size_above); });
    UseSize(m_part.sectors);
    connect(m_size, &QLineEdit::textChanged, this, [this]() { ReadSize(); });
    ReadSize();
    resize(sizeHint().width() + 120, sizeHint().height());
}

// Every digit: a suggested size has to come back to the same sector
void ResizeDialog::UseSize(uint64_t sectors)
{
    m_size->setText(qstr(format("%.17g", (double)sectors / SECTORS_PER_MB)));
}

void ResizeDialog::ReadSize()
{
    const double max_mb = (double)m_part.max_sectors / SECTORS_PER_MB;
    const double mb = std::max(0.0, std::min(m_size->text().trimmed().toDouble(), max_mb));
    m_new_sectors = ((uint64_t)(mb * SECTORS_PER_MB)) & ~(uint64_t)(LBA_ALIGNMENT - 1);
    Update();
}

bool ResizeDialog::KeepsData() const
{
    return m_new_sectors != m_part.sectors && (m_kind == FATX_RESIZE_KIND_IN_PLACE || m_kind == FATX_RESIZE_KIND_MOVES);
}

void ResizeDialog::Update()
{
    const bool same = m_new_sectors == m_part.sectors;
    if (!same)
    {
        m_kind = FatxClassifyResize(m_part.sectors, m_part.usage, m_new_sectors);
    }
    const bool keeps = KeepsData();
    std::string verdict = "Type a new size: the status shows whether the data can be kept.";
    if (keeps)
    {
        verdict = m_kind == FATX_RESIZE_KIND_IN_PLACE ? "Keeps the data: only the size changes."
                                                      : "Keeps the data: the FAT changes size, clusters move and are renumbered.";
    }
    else if (!same)
    {
        verdict = "The data can't be kept at " + megabytes_text(m_new_sectors) + ".";
    }
    m_verdict->setText(qstr(verdict));
    set_tone(m_verdict, same ? TONE_TEXT : (keeps ? TONE_GOOD : TONE_ERROR));
    OfferKeepingSizes(!same && !keeps);
    m_ok->setEnabled(keeps);
}

void ResizeDialog::OfferKeepingSizes(bool offer)
{
    m_size_below = offer ? FatxKeepingSizeBelow(m_part.sectors, m_part.usage, m_new_sectors) : 0;
    m_size_above = offer ? FatxKeepingSizeAbove(m_part.sectors, m_part.usage, m_new_sectors) : 0;
    if (m_size_above > m_part.max_sectors)
    {
        m_size_above = 0;
    }
    m_nearest->setVisible(m_size_below != 0 || m_size_above != 0);
    m_below->setVisible(m_size_below != 0);
    m_below->setText(qstr(megabytes_text(m_size_below)));
    m_above->setVisible(m_size_above != 0);
    m_above->setText(qstr(megabytes_text(m_size_above)));
}

// ---- Create image

NewImageDialog::NewImageDialog(QWidget *owner) : QDialog(owner)
{
    setWindowTitle("Create image");
    QVBoxLayout *layout = new QVBoxLayout(this);

    QHBoxLayout *kinds = new QHBoxLayout;
    QRadioButton *hdd = new QRadioButton("Xbox &hard drive");
    QRadioButton *memory_unit = new QRadioButton("&Memory unit");
    memory_unit->setChecked(true);
    kinds->addWidget(hdd);
    kinds->addWidget(memory_unit);
    kinds->addStretch();
    layout->addLayout(kinds);

    QHBoxLayout *file_row = new QHBoxLayout;
    m_file = new QLineEdit;
    m_file->setReadOnly(true);
    QPushButton *browse = new QPushButton("&Browse...");
    browse->setAutoDefault(false);
    file_row->addWidget(new QLabel("File:"));
    file_row->addWidget(m_file, 1);
    file_row->addWidget(browse);
    layout->addLayout(file_row);

    m_description = wrapping_label();
    layout->addWidget(m_description);

    QHBoxLayout *size_row = new QHBoxLayout;
    m_size_label = new QLabel;
    m_size = new QLineEdit;
    m_size->setMaximumWidth(120);
    m_size_label->setBuddy(m_size);
    size_row->addWidget(m_size_label);
    size_row->addWidget(m_size);
    size_row->addStretch();
    layout->addLayout(size_row);

    m_hdd_options = new QWidget;
    QGridLayout *hdd_layout = new QGridLayout(m_hdd_options);
    hdd_layout->setContentsMargins(0, 0, 0, 0);
    m_layout = new QComboBox;
    fill_layouts(m_layout, m_spec.layout);
    m_lba48_v4 = new QCheckBox("LBA48 v4 table (needs a v4 BIOS such as Cerbios)");
    m_lba48_v4->setChecked(m_spec.lba48_v4);
    hdd_layout->addWidget(new QLabel("Layout:"), 0, 0);
    hdd_layout->addWidget(m_layout, 0, 1);
    hdd_layout->addWidget(m_lba48_v4, 1, 1);
    hdd_layout->setColumnStretch(2, 1);
    layout->addWidget(m_hdd_options);

    m_fill_options = new QWidget;
    QHBoxLayout *fill_layout = new QHBoxLayout(m_fill_options);
    fill_layout->setContentsMargins(0, 0, 0, 0);
    m_from = new QLineEdit("(empty)");
    m_from->setReadOnly(true);
    QPushButton *pick_from = new QPushButton("&Folder...");
    QPushButton *clear_from = new QPushButton("C&lear");
    pick_from->setAutoDefault(false);
    clear_from->setAutoDefault(false);
    fill_layout->addWidget(new QLabel("Fill from:"));
    fill_layout->addWidget(m_from, 1);
    fill_layout->addWidget(pick_from);
    fill_layout->addWidget(clear_from);
    layout->addWidget(m_fill_options);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    m_ok = buttons->addButton("Create", QDialogButtonBox::AcceptRole);
    m_ok->setEnabled(false); // Until there's a file
    layout->addStretch();
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_ok, &QPushButton::clicked, this, [this]() { Accept(); });
    connect(browse, &QPushButton::clicked, this, [this]() { PickFile(); });
    connect(pick_from, &QPushButton::clicked, this, [this]() { PickFolder(); });
    connect(clear_from, &QPushButton::clicked, this, [this]() {
        m_spec.from.clear();
        m_from->setText("(empty)");
    });
    connect(hdd, &QRadioButton::toggled, this, [this](bool checked) {
        ReadSize();
        m_spec.kind = checked ? NEW_IMAGE_XBOX_HDD : NEW_IMAGE_MEMORY_UNIT;
        ShowKind();
    });
    // Shows the size that will be used
    connect(m_size, &QLineEdit::editingFinished, this, [this]() {
        ReadSize();
        ShowKind();
    });
    ShowKind();
    resize(560, sizeHint().height());
}

void NewImageDialog::ShowKind()
{
    const bool hdd = m_spec.kind == NEW_IMAGE_XBOX_HDD;
    m_description->setText(hdd ? HDD_DESCRIPTION : MEMORY_UNIT_DESCRIPTION);
    m_size_label->setText(hdd ? "&Size (GB):" : "&Size (MB):");
    m_size->setText(qstr(hdd ? format("%.1f", m_spec.hdd_gb) : format("%.0f", m_spec.mu_mb)));
    m_hdd_options->setVisible(hdd);
    m_fill_options->setVisible(!hdd);
}

void NewImageDialog::ReadSize()
{
    const double typed = m_size->text().trimmed().toDouble();
    if (m_spec.kind == NEW_IMAGE_XBOX_HDD)
    {
        const double min_gb = (double)XBOX_HDD_MIN_BYTES / (1024.0 * 1024.0 * 1024.0);
        m_spec.hdd_gb = clamped(typed, min_gb, MAX_HDD_GB);
    }
    else
    {
        m_spec.mu_mb = clamped(typed, 1.0, (double)(FORMAT_MAX_BYTES / (1024 * 1024)));
    }
}

void NewImageDialog::PickFile()
{
    QFileDialog dialog(this, "Create image", m_file->text(), IMAGE_FILTER);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix("img");
    if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty())
    {
        const QString path = dialog.selectedFiles().first();
        m_spec.path = qpath(path).native();
        m_file->setText(path);
        m_ok->setEnabled(true);
    }
}

void NewImageDialog::PickFolder()
{
    const QString folder = QFileDialog::getExistingDirectory(this, "Fill from");
    if (!folder.isEmpty())
    {
        m_spec.from = qpath(folder).native();
        m_from->setText(folder);
    }
}

void NewImageDialog::Accept()
{
    if (m_spec.path.empty())
    {
        return;
    }
    ReadSize();
    m_spec.layout = m_layout->currentIndex();
    m_spec.lba48_v4 = m_lba48_v4->isChecked();
    accept();
}

// ---- A name

NameDialog::NameDialog(const NameRule &rule, const std::string &initial, QWidget *owner) : QDialog(owner), m_rule(rule), m_name(initial)
{
    setWindowTitle(qstr(rule.Title()));
    QVBoxLayout *layout = new QVBoxLayout(this);
    QHBoxLayout *row = new QHBoxLayout;
    m_edit = new QLineEdit;
    m_edit->setMaxLength(rule.MaxLength());
    row->addWidget(new QLabel(qstr(rule.Label())));
    row->addWidget(m_edit, 1);
    layout->addLayout(row);
    m_problem = wrapping_label();
    set_tone(m_problem, TONE_ERROR);
    layout->addWidget(m_problem);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    m_ok = buttons->addButton(qstr(rule.ButtonText()), QDialogButtonBox::AcceptRole);
    m_ok->setDefault(true);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_ok, &QPushButton::clicked, this, [this]() {
        if (m_rule.Problem(m_name).empty())
        {
            accept();
        }
    });
    m_edit->setText(qstr(initial));
    m_edit->selectAll();
    connect(m_edit, &QLineEdit::textChanged, this, [this]() { Update(); });
    Update();
    resize(420, sizeHint().height());
}

void NameDialog::Update()
{
    m_name = ustr(m_edit->text());
    const std::string problem = m_rule.Problem(m_name);
    m_problem->setText(m_name.empty() ? QString() : qstr(problem)); // Nothing typed yet: no complaint
    m_ok->setEnabled(problem.empty());
}

// ---- Viewing a file

void show_view(QWidget *owner, const std::string &title, const std::string &text)
{
    QDialog dialog(owner);
    dialog.setWindowTitle(qstr(title));
    QVBoxLayout *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(0, 0, 0, 0);
    QPlainTextEdit *view = new QPlainTextEdit;
    view->setReadOnly(true);
    view->setLineWrapMode(QPlainTextEdit::NoWrap);
    view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    QString shown = qstr(text);
    shown.remove('\r');
    view->setPlainText(shown);
    layout->addWidget(view);
    dialog.resize(840, 520);
    dialog.exec();
}

// ---- Picking a drive

DriveDialog::DriveDialog(DriveChoice &choice, const std::vector<DriveInfo> &drives, QWidget *owner)
    : QDialog(owner), m_choice(choice), m_drives(drives)
{
    setWindowTitle(qstr(choice.Title()));
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(wrapping_label(qstr(choice.Intro())));

    m_list = new QTreeWidget;
    m_list->setRootIsDecorated(false);
    m_list->setUniformRowHeights(true);
    m_list->setHeaderLabels({"Drive", "Model", "Size", "Contents"});
    m_list->headerItem()->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
    layout->addWidget(m_list, 1);

    m_reason = wrapping_label();
    layout->addWidget(m_reason);

    QWidget *options = new QWidget;
    QGridLayout *options_layout = new QGridLayout(options);
    options_layout->setContentsMargins(0, 0, 0, 0);
    m_layout = new QComboBox;
    fill_layouts(m_layout, XBOX_HDD_F);
    m_lba48_v4 = new QCheckBox("LBA48 v4 table (over 2 TB, partitions over 1 TB; needs a v4 BIOS such as Cerbios)");
    m_lba48_v4->setChecked(true);
    options_layout->addWidget(new QLabel("Layout:"), 0, 0);
    options_layout->addWidget(m_layout, 0, 1);
    options_layout->addWidget(m_lba48_v4, 1, 0, 1, 3);
    options_layout->setColumnStretch(2, 1);
    options->setVisible(choice.AsksLayout());
    layout->addWidget(options);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    QPushButton *look_again = buttons->addButton("Look again", QDialogButtonBox::ResetRole);
    m_ok = buttons->addButton(qstr(choice.ButtonText()), QDialogButtonBox::AcceptRole);
    m_ok->setDefault(true);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_ok, &QPushButton::clicked, this, [this]() { Accept(); });
    connect(look_again, &QPushButton::clicked, this, [this]() { done(LOOK_AGAIN); });
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, [this]() { Update(); });
    connect(m_list, &QTreeWidget::itemDoubleClicked, this, [this]() { Accept(); });
    FillList();
    Update();
    resize(720, 440);
}

void DriveDialog::FillList()
{
    for (const DriveInfo &drive : m_drives)
    {
        if (!m_choice.Lists(drive))
        {
            continue;
        }
        m_shown.push_back(drive);
        QTreeWidgetItem *item = new QTreeWidgetItem(
            m_list, QStringList{qstr(drive_name(drive.number)), qstr(drive.model), qstr(size_text(drive.bytes)), qstr(m_choice.Holds(drive))});
        item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
    }
    for (int column = 0; column < 3; column++)
    {
        m_list->resizeColumnToContents(column);
    }
}

int DriveDialog::SelectedRow() const
{
    const QList<QTreeWidgetItem *> selected = m_list->selectedItems();
    return selected.isEmpty() ? -1 : m_list->indexOfTopLevelItem(selected.first());
}

bool DriveDialog::CanPick(int row) const
{
    return row >= 0 && row < (int)m_shown.size() && m_choice.Refusal(m_shown[row]).empty();
}

void DriveDialog::Update()
{
    const int row = SelectedRow();
    std::string reason;
    if (m_shown.empty())
    {
        reason = "None found.";
    }
    else if (row >= 0)
    {
        reason = m_choice.Refusal(m_shown[row]);
    }
    m_reason->setText(qstr(reason));
    m_ok->setEnabled(CanPick(row));
}

void DriveDialog::Accept()
{
    const int row = SelectedRow();
    if (!CanPick(row))
    {
        return;
    }
    m_picked = row;
    m_choice.SetLayout(m_layout->currentIndex(), m_lba48_v4->isChecked());
    accept();
}

} // namespace fatxgui
