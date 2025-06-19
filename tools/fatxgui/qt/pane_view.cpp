// See pane_view.hpp

#include "pane_view.hpp"

#include <QCollator>
#include <QDrag>
#include <QFileIconProvider>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QMimeData>
#include <QMimeDatabase>
#include <QPushButton>
#include <QRegularExpression>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <map>

#include "qt_util.hpp"
#include "resource.h"

namespace fatxgui
{

namespace
{

const char PANE_MIME[] = "application/x-fatxgui-pane";
const char PATH_SEPARATOR[] = "  ›  "; // " › "
const int ORDER_ROLE = Qt::UserRole;

// By its kind and name, without touching the disk
QIcon icon_for(const std::string &name, PaneRowKind kind)
{
    static QFileIconProvider provider;
    static std::map<QString, QIcon> by_type;
    if (kind == PANE_ROW_DRIVE)
    {
        return provider.icon(QFileIconProvider::Drive);
    }
    if (kind == PANE_ROW_FOLDER)
    {
        return provider.icon(QFileIconProvider::Folder);
    }
    const QMimeType type = QMimeDatabase().mimeTypeForFile(qstr(name), QMimeDatabase::MatchExtension);
    const auto found = by_type.find(type.name());
    if (found != by_type.end())
    {
        return found->second;
    }
    const QIcon icon = QIcon::fromTheme(type.iconName(), QIcon::fromTheme(type.genericIconName(), provider.icon(QFileIconProvider::File)));
    by_type[type.name()] = icon;
    return icon;
}

// Folders first, then by the column: name (numbers by their value), size or date
class RowOrder
{
  public:
    RowOrder(const std::vector<PaneRow> &rows, int column, bool descending) : m_rows(rows), m_column(column), m_descending(descending)
    {
        m_names.setNumericMode(true);
        m_names.setCaseSensitivity(Qt::CaseInsensitive);
    }
    bool operator()(int left, int right) const
    {
        const PaneRow &a = m_rows[left];
        const PaneRow &b = m_rows[right];
        if ((a.kind == PANE_ROW_FILE) != (b.kind == PANE_ROW_FILE))
        {
            return b.kind == PANE_ROW_FILE;
        }
        return m_descending ? Before(b, a) : Before(a, b);
    }

  private:
    bool Before(const PaneRow &a, const PaneRow &b) const
    {
        if (m_column == 1 && a.bytes != b.bytes)
        {
            return a.bytes < b.bytes;
        }
        if (m_column == 2 && a.modified_key != b.modified_key)
        {
            return a.modified_key < b.modified_key;
        }
        return m_names.compare(qstr(a.label), qstr(b.label)) < 0;
    }

    const std::vector<PaneRow> &m_rows;
    const int m_column;
    const bool m_descending;
    QCollator m_names;
};

} // namespace

// ---- The list

PaneList::PaneList(BrowserSide side, PaneEvents &events) : m_side(side), m_events(events)
{
    setRootIsDecorated(false);
    setUniformRowHeights(true);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setAllColumnsShowFocus(true);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(false);
    setDragDropMode(QAbstractItemView::DragDrop);
}

void PaneList::keyPressEvent(QKeyEvent *event)
{
    const Qt::KeyboardModifiers modifiers = event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier);
    if (modifiers == Qt::NoModifier || (modifiers == Qt::ShiftModifier && event->key() != Qt::Key_Tab))
    {
        switch (event->key())
        {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            m_events.activated();
            m_events.run(ID_FILE_OPEN);
            return;
        case Qt::Key_Backspace:
            m_events.activated();
            m_events.run(ID_GO_UP);
            return;
        case Qt::Key_Tab:
            m_events.activated();
            m_events.run(ID_GO_OTHER_PANE);
            return;
        default:
            break;
        }
    }
    QTreeWidget::keyPressEvent(event);
}

void PaneList::focusInEvent(QFocusEvent *event)
{
    QTreeWidget::focusInEvent(event);
    m_events.activated();
}

void PaneList::mousePressEvent(QMouseEvent *event)
{
    m_events.activated();
    QTreeWidget::mousePressEvent(event);
}

void PaneList::contextMenuEvent(QContextMenuEvent *)
{
    m_events.activated();
    m_events.context_menu();
}

void PaneList::startDrag(Qt::DropActions)
{
    if (selectedItems().isEmpty())
    {
        return;
    }
    m_events.activated();
    QMimeData *data = new QMimeData;
    data->setData(PANE_MIME, QByteArray::number((int)m_side));
    QDrag *drag = new QDrag(this);
    drag->setMimeData(data);
    drag->exec(Qt::CopyAction);
}

// The other pane's selection (not that of another fatxgui, whose drags have
// no source here), or files from another program onto the partition
bool PaneList::Takes(const QDropEvent &event) const
{
    const QMimeData *data = event.mimeData();
    if (data->hasFormat(PANE_MIME))
    {
        return event.source() != nullptr && data->data(PANE_MIME).toInt() != (int)m_side;
    }
    return m_side == SIDE_PARTITION && data->hasUrls();
}

void PaneList::dragEnterEvent(QDragEnterEvent *event)
{
    if (Takes(*event))
    {
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
    else
    {
        event->ignore();
    }
}

void PaneList::dragMoveEvent(QDragMoveEvent *event)
{
    if (Takes(*event))
    {
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
    else
    {
        event->ignore();
    }
}

void PaneList::dropEvent(QDropEvent *event)
{
    const QMimeData *data = event->mimeData();
    if (!Takes(*event))
    {
        event->ignore();
        return;
    }
    event->setDropAction(Qt::CopyAction);
    event->accept();
    if (data->hasFormat(PANE_MIME))
    {
        m_events.dropped_from_other();
        return;
    }
    std::vector<std::filesystem::path> paths;
    for (const QUrl &url : data->urls())
    {
        if (url.isLocalFile())
        {
            paths.push_back(qpath(url.toLocalFile()));
        }
    }
    m_events.dropped_files(paths);
}

// ---- The pane

PaneView::PaneView(BrowserPane &pane, BrowserSide side, QWidget *parent) : QWidget(parent), m_pane(pane)
{
    m_events.changed = [] {};
    m_events.activated = [] {};
    m_events.run = [](int) {};
    m_events.context_menu = [] {};
    m_events.dropped_from_other = [] {};
    m_events.dropped_files = [](const std::vector<std::filesystem::path> &) {};

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    QHBoxLayout *bar = new QHBoxLayout;
    m_up = new QPushButton("Up");
    QPushButton *refresh = new QPushButton("Refresh");
    m_up->setFocusPolicy(Qt::TabFocus);
    refresh->setFocusPolicy(Qt::TabFocus);
    m_path = new QLabel;
    m_path->setTextFormat(Qt::RichText);
    m_path->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    m_path->setMinimumWidth(50);
    m_path->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    bar->addWidget(m_up);
    bar->addWidget(refresh);
    bar->addSpacing(6);
    bar->addWidget(m_path, 1);
    layout->addLayout(bar);

    m_error = new QLabel;
    m_error->setWordWrap(true);
    set_tone(m_error, TONE_ERROR);
    m_error->hide();
    layout->addWidget(m_error);

    m_list = new PaneList(side, m_events);
    m_list->setHeaderLabels({"Name", "Size", "Modified"});
    m_list->headerItem()->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
    m_list->header()->setSectionsClickable(true);
    m_list->header()->setSortIndicatorShown(true);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    const QFontMetrics metrics(m_list->font());
    m_list->setColumnWidth(1, metrics.horizontalAdvance("1023.99 MB") + 16);
    m_list->setColumnWidth(2, metrics.horizontalAdvance("2026-11-15 13:05") + 16);
    layout->addWidget(m_list, 1);

    m_status = new QLabel;
    layout->addWidget(m_status);

    connect(m_up, &QPushButton::clicked, this, [this]() {
        Up();
        m_events.changed();
    });
    connect(refresh, &QPushButton::clicked, this, [this]() {
        Reload();
        m_events.changed();
    });
    connect(m_path, &QLabel::linkActivated, this, [this](const QString &link) {
        m_pane.GoBackTo(link.toInt());
        Update();
        m_events.changed();
    });
    connect(m_list->header(), &QHeaderView::sectionClicked, this, [this](int column) { SortBy(column); });
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, [this]() {
        if (!m_updating)
        {
            ReadSelection();
            m_events.changed();
        }
    });
    connect(m_list, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *, int) {
        // Double click (Enter comes through the list's keys)
        m_events.activated();
        m_events.run(ID_FILE_OPEN);
    });
}

bool PaneView::AtRoot() const
{
    return m_pane.PathParts().size() < 2;
}

void PaneView::Sort()
{
    const std::vector<PaneRow> &rows = m_pane.Rows();
    m_order.clear();
    for (int i = 0; i < (int)rows.size(); i++)
    {
        m_order.push_back(i);
    }
    const bool drives = !rows.empty() && rows[0].kind == PANE_ROW_DRIVE;
    if (!drives) // Drives keep their order
    {
        std::sort(m_order.begin(), m_order.end(), RowOrder(rows, m_sort_column, m_descending));
    }
    if (!AtRoot())
    {
        m_order.insert(m_order.begin(), PARENT_ROW);
    }
}

void PaneView::Update(const std::string &focus_name)
{
    m_updating = true;
    m_error->setText(qstr(m_pane.Error()));
    m_error->setVisible(!m_pane.Error().empty());
    Sort();
    FillList();
    m_list->header()->setSortIndicator(m_sort_column, m_descending ? Qt::DescendingOrder : Qt::AscendingOrder);
    m_up->setEnabled(!AtRoot());
    ShowPath();
    Focus(focus_name);
    m_updating = false;
    ReadSelection();
}

void PaneView::Reload()
{
    const std::string focused = FocusedName();
    m_pane.Refresh();
    Update(focused);
}

void PaneView::FillList()
{
    const std::vector<PaneRow> &rows = m_pane.Rows();
    m_list->setUpdatesEnabled(false);
    m_list->clear();
    QList<QTreeWidgetItem *> items;
    for (int i = 0; i < (int)m_order.size(); i++)
    {
        const bool parent = m_order[i] == PARENT_ROW;
        QTreeWidgetItem *item = new QTreeWidgetItem;
        item->setData(0, ORDER_ROLE, i);
        if (parent)
        {
            item->setText(0, "..");
            item->setIcon(0, icon_for("..", PANE_ROW_FOLDER));
            item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsDropEnabled); // Never selected
        }
        else
        {
            const PaneRow &row = rows[m_order[i]];
            item->setText(0, qstr(row.label));
            item->setIcon(0, icon_for(row.label, row.kind));
            item->setText(1, qstr(row.size));
            item->setText(2, qstr(row.modified));
            item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
        }
        items.push_back(item);
    }
    m_list->addTopLevelItems(items);
    m_list->setUpdatesEnabled(true);
}

void PaneView::ShowPath()
{
    const std::vector<std::string> parts = m_pane.PathParts();
    const size_t first = FirstShownPart(parts);
    QString text;
    for (size_t i = 0; i < parts.size(); i = i == 0 ? first : i + 1)
    {
        const bool last = i + 1 == parts.size();
        const QString part = qstr(parts[i]).toHtmlEscaped();
        text += last ? part : QString("<a href=\"%1\">%2</a>").arg(i).arg(part) + PATH_SEPARATOR;
        if (i == 0 && first > 1)
        {
            text += QString("...") + PATH_SEPARATOR;
        }
    }
    m_path->setText(text);
}

// A long path keeps its root and as many of its last folders as fit
size_t PaneView::FirstShownPart(const std::vector<std::string> &parts) const
{
    const QFontMetrics metrics(m_path->font());
    const int room = m_path->width();
    size_t first = 1;
    for (; first + 1 < parts.size(); first++)
    {
        QString shown = qstr(parts[0]) + (first > 1 ? QString(PATH_SEPARATOR) + "..." : QString());
        for (size_t i = first; i < parts.size(); i++)
        {
            shown += PATH_SEPARATOR + qstr(parts[i]);
        }
        if (metrics.horizontalAdvance(shown) <= room)
        {
            break;
        }
    }
    return first;
}

void PaneView::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    ShowPath(); // What fits changed
}

void PaneView::SetActive(bool active)
{
    QFont font = m_path->font();
    font.setBold(active);
    m_path->setFont(font);
    ShowPath();
}

int PaneView::OrderOf(const QTreeWidgetItem *item) const
{
    if (item == nullptr)
    {
        return PARENT_ROW;
    }
    const int index = item->data(0, ORDER_ROLE).toInt();
    return index >= 0 && index < (int)m_order.size() ? m_order[index] : PARENT_ROW;
}

int PaneView::FocusedRow() const
{
    return OrderOf(m_list->currentItem());
}

std::string PaneView::FocusedName() const
{
    const int row = FocusedRow();
    return row < 0 ? std::string() : m_pane.Rows()[row].label;
}

// The cursor on that name, or on the first row: focused, not selected
void PaneView::Focus(const std::string &name)
{
    if (m_list->topLevelItemCount() == 0)
    {
        return;
    }
    int target = 0;
    for (int i = 0; i < (int)m_order.size(); i++)
    {
        if (m_order[i] != PARENT_ROW && m_pane.Rows()[m_order[i]].label == name)
        {
            target = i;
        }
    }
    QTreeWidgetItem *item = m_list->topLevelItem(target);
    m_list->setCurrentItem(item, 0, QItemSelectionModel::NoUpdate);
    m_list->scrollToItem(item);
}

std::vector<int> PaneView::SelectedRows() const
{
    std::vector<int> rows;
    for (int i = 0; i < m_list->topLevelItemCount(); i++)
    {
        QTreeWidgetItem *item = m_list->topLevelItem(i);
        if (item->isSelected() && m_order[i] != PARENT_ROW)
        {
            rows.push_back(m_order[i]);
        }
    }
    return rows;
}

void PaneView::ReadSelection()
{
    std::vector<bool> selected(m_pane.Rows().size(), false);
    for (const int row : SelectedRows())
    {
        selected[row] = true;
    }
    m_pane.SetSelected(selected);
    m_status->setText(qstr(m_pane.Status()));
}

int PaneView::Activate(QTreeWidgetItem *item)
{
    if (item == nullptr)
    {
        return -1;
    }
    const int row = OrderOf(item);
    if (row == PARENT_ROW)
    {
        Up();
        return -1;
    }
    if (m_pane.Rows()[row].kind == PANE_ROW_FILE)
    {
        return row;
    }
    m_pane.Open(row);
    Update();
    return -1;
}

int PaneView::OpenFocused()
{
    return Activate(m_list->currentItem());
}

// The cursor lands on the folder just left
void PaneView::Up()
{
    const std::vector<std::string> parts = m_pane.PathParts();
    if (parts.size() < 2)
    {
        return;
    }
    m_pane.GoBackTo((int)parts.size() - 2);
    Update(parts.back());
}

void PaneView::Root()
{
    m_pane.GoBackTo(0);
    Update();
}

void PaneView::SelectAll(bool selected)
{
    m_updating = true;
    for (int i = 0; i < m_list->topLevelItemCount(); i++)
    {
        if (m_order[i] != PARENT_ROW)
        {
            m_list->topLevelItem(i)->setSelected(selected);
        }
    }
    m_updating = false;
    ReadSelection();
}

void PaneView::InvertSelection()
{
    m_updating = true;
    for (int i = 0; i < m_list->topLevelItemCount(); i++)
    {
        QTreeWidgetItem *item = m_list->topLevelItem(i);
        if (m_order[i] != PARENT_ROW)
        {
            item->setSelected(!item->isSelected());
        }
    }
    m_updating = false;
    ReadSelection();
}

void PaneView::SelectMatching(const std::string &pattern)
{
    // "*.*" is every name, as on Windows, not only those with a dot
    const QString wildcard = pattern == "*.*" ? QString("*") : qstr(pattern);
    const QRegularExpression match(QRegularExpression::wildcardToRegularExpression(wildcard), QRegularExpression::CaseInsensitiveOption);
    m_updating = true;
    for (int i = 0; i < m_list->topLevelItemCount(); i++)
    {
        if (m_order[i] != PARENT_ROW && match.match(qstr(m_pane.Rows()[m_order[i]].label)).hasMatch())
        {
            m_list->topLevelItem(i)->setSelected(true);
        }
    }
    m_updating = false;
    ReadSelection();
}

// Again the same column: the other way round
void PaneView::SortBy(int column)
{
    m_descending = column == m_sort_column && !m_descending;
    m_sort_column = column;
    Update(FocusedName());
}

} // namespace fatxgui
