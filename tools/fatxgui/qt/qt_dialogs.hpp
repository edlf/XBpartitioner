#ifndef FATXGUI_QT_DIALOGS_HPP_
#define FATXGUI_QT_DIALOGS_HPP_

// The Qt windows' dialogs: confirmations and messages, resizing, creating
// an image, a name, viewing a file and picking a drive

#include <QDialog>

#include <string>
#include <vector>

#include "commands.hpp"
#include "dialogs.hpp"
#include "drive_choice.hpp"
#include "name_rules.hpp"

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;

namespace fatxgui
{

// Shows what Dialogs holds and gives it the answer
void answer_dialog(QWidget *owner, Dialogs &dialogs);

// Resize, keeping the data: says whether the typed size can keep it, or
// offers the nearest sizes that do
class ResizeDialog : public QDialog
{
  public:
    ResizeDialog(const Part &part, QWidget *owner);
    // After exec() returned Accepted
    uint64_t NewSectors() const
    {
        return m_new_sectors;
    }
    FatxResizeKind Kind() const
    {
        return m_kind;
    }

  private:
    void ReadSize();
    // The verdict, the suggestions and the button follow the size
    void Update();
    void OfferKeepingSizes(bool offer);
    void UseSize(uint64_t sectors);
    bool KeepsData() const;

    const Part m_part;
    uint64_t m_new_sectors = 0;
    uint64_t m_size_below = 0;
    uint64_t m_size_above = 0;
    FatxResizeKind m_kind = FATX_RESIZE_KIND_IN_PLACE;
    QLineEdit *m_size = nullptr;
    QLabel *m_verdict = nullptr;
    QLabel *m_nearest = nullptr;
    QPushButton *m_below = nullptr;
    QPushButton *m_above = nullptr;
    QPushButton *m_ok = nullptr;
};

class NewImageDialog : public QDialog
{
  public:
    explicit NewImageDialog(QWidget *owner);
    // After exec() returned Accepted
    const NewImage &Spec() const
    {
        return m_spec;
    }

  private:
    // Each kind has its own size and choices
    void ShowKind();
    // The size typed, kept within what the kind allows
    void ReadSize();
    void PickFile();
    void PickFolder();
    void Accept();

    NewImage m_spec;
    QLineEdit *m_file = nullptr;
    QLabel *m_description = nullptr;
    QLabel *m_size_label = nullptr;
    QLineEdit *m_size = nullptr;
    QWidget *m_hdd_options = nullptr;
    QComboBox *m_layout = nullptr;
    QCheckBox *m_lba48_v4 = nullptr;
    QWidget *m_fill_options = nullptr;
    QLineEdit *m_from = nullptr;
    QPushButton *m_ok = nullptr;
};

class NameDialog : public QDialog
{
  public:
    NameDialog(const NameRule &rule, const std::string &initial, QWidget *owner);
    // After exec() returned Accepted
    const std::string &Name() const
    {
        return m_name;
    }

  private:
    void Update();

    const NameRule &m_rule;
    std::string m_name;
    QLineEdit *m_edit = nullptr;
    QLabel *m_problem = nullptr;
    QPushButton *m_ok = nullptr;
};

// A file's start as text or a hex dump, read only
void show_view(QWidget *owner, const std::string &title, const std::string &text);

class DriveDialog : public QDialog
{
  public:
    // Closed with: look for the drives again, then show it again
    static constexpr int LOOK_AGAIN = 100;

    DriveDialog(DriveChoice &choice, const std::vector<DriveInfo> &drives, QWidget *owner);

    // The drive picked; only after exec() returned Accepted
    const DriveInfo &Picked() const
    {
        return m_shown[m_picked];
    }

  private:
    void FillList();
    // The pick button and the reason follow the selected drive
    void Update();
    void Accept();
    bool CanPick(int row) const;
    int SelectedRow() const;

    DriveChoice &m_choice;
    const std::vector<DriveInfo> m_drives;
    std::vector<DriveInfo> m_shown; // Alongside the list
    int m_picked = 0;
    QTreeWidget *m_list = nullptr;
    QLabel *m_reason = nullptr;
    QComboBox *m_layout = nullptr;
    QCheckBox *m_lba48_v4 = nullptr;
    QPushButton *m_ok = nullptr;
};

} // namespace fatxgui

#endif // FATXGUI_QT_DIALOGS_HPP_
