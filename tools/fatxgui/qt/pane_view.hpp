#ifndef FATXGUI_QT_PANE_VIEW_HPP_
#define FATXGUI_QT_PANE_VIEW_HPP_

// One pane of the file browser: Up, Refresh, the path as links back to its
// parts, the list and a status line. The list is sorted by the column
// clicked, folders first, with ".." on top below the root.

#include <QTreeWidget>
#include <QWidget>

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "browser_pane.hpp"

class QLabel;
class QPushButton;

namespace fatxgui
{

enum BrowserSide
{
    SIDE_PC,
    SIDE_PARTITION
};

// What the pane's list tells the browser about
struct PaneEvents
{
    std::function<void()> changed;  // The pane or its selection changed
    std::function<void()> activated; // Clicked or focused: commands act on it
    std::function<void(int id)> run; // A command from a key: ID_FILE_OPEN, ID_GO_UP...
    std::function<void()> context_menu;
    std::function<void()> dropped_from_other; // The other pane's selection dropped here
    std::function<void(const std::vector<std::filesystem::path> &)> dropped_files; // From another program
};

// The list itself: keys and drag and drop
class PaneList : public QTreeWidget
{
  public:
    PaneList(BrowserSide side, PaneEvents &events);

  protected:
    void keyPressEvent(QKeyEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void startDrag(Qt::DropActions actions) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

  private:
    bool Takes(const QDropEvent &event) const;

    const BrowserSide m_side;
    PaneEvents &m_events;
};

class PaneView : public QWidget
{
  public:
    PaneView(BrowserPane &pane, BrowserSide side, QWidget *parent = nullptr);

    PaneEvents &Events()
    {
        return m_events;
    }
    // Shows what the pane has now, the cursor on the row of that name
    void Update(const std::string &focus_name = std::string());
    // Reads the folder again, the cursor staying where it was
    void Reload();
    QTreeWidget *List() const
    {
        return m_list;
    }
    // Bold marks the pane the commands act on
    void SetActive(bool active);

    // The pane's rows that are selected, in the list's order
    std::vector<int> SelectedRows() const;
    // The pane's row under the cursor; -1 if none, or ".."
    int FocusedRow() const;
    // Enter: opens what's under the cursor. -1, or the file's row.
    int OpenFocused();
    void Up();
    void Root();
    void SelectAll(bool selected);
    void InvertSelection();
    // Adds the names that match, with * and ?
    void SelectMatching(const std::string &pattern);

  protected:
    void resizeEvent(QResizeEvent *event) override;

  private:
    static constexpr int PARENT_ROW = -1; // ".."

    void Sort();
    void FillList();
    void ShowPath();
    // The first part after the root that's shown: those before it don't fit
    size_t FirstShownPart(const std::vector<std::string> &parts) const;
    void ReadSelection();
    void SortBy(int column);
    bool AtRoot() const;
    std::string FocusedName() const;
    void Focus(const std::string &name);
    // -1, or the file's row
    int Activate(QTreeWidgetItem *item);
    int OrderOf(const QTreeWidgetItem *item) const;

    BrowserPane &m_pane;
    PaneEvents m_events;
    QPushButton *m_up = nullptr;
    QLabel *m_path = nullptr;
    QLabel *m_error = nullptr;
    PaneList *m_list = nullptr;
    QLabel *m_status = nullptr;
    std::vector<int> m_order; // The pane's row for each list item
    int m_sort_column = 0;
    bool m_descending = false;
    bool m_updating = false;
};

} // namespace fatxgui

#endif // FATXGUI_QT_PANE_VIEW_HPP_
