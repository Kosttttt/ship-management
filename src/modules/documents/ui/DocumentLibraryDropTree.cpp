#include "modules/documents/ui/DocumentLibraryDropTree.h"

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMouseEvent>
#include <QDebug>

namespace {

// How much of a row's height counts as "between two rows" rather than "on
// this one". A quarter at each end leaves the middle half for dropping into
// a row, which is the commoner intention.
constexpr double kEdgeShare = 0.25;

} // namespace

DocumentLibraryDropTree::DocumentLibraryDropTree(QWidget* parent)
    : QTreeWidget(parent)
{
    setDragEnabled(true);
    setAcceptDrops(true);
    setDragDropMode(QAbstractItemView::InternalMove);
    // Qt's own move would reparent the item in the widget and leave the
    // database behind. Every drop goes through the move code instead, and
    // the tree is rebuilt from what that wrote.
    setDropIndicatorShown(true);
    setDefaultDropAction(Qt::MoveAction);
}

void DocumentLibraryDropTree::setDropRules(Allow allow, Perform perform)
{
    m_allow   = std::move(allow);
    m_perform = std::move(perform);
}

const QTreeWidgetItem* DocumentLibraryDropTree::rowAt(const QPoint& point, Where* where) const
{
    const QTreeWidgetItem* onto = itemAt(point);
    if (onto == nullptr) {
        return nullptr;
    }

    const QRect row  = visualItemRect(onto);
    const int   edge = qMax(2, int(row.height() * kEdgeShare));
    if (point.y() < row.top() + edge) {
        *where = Where::Above;
    } else if (point.y() > row.bottom() - edge) {
        *where = Where::Below;
    } else {
        *where = Where::On;
    }
    return onto;
}

void DocumentLibraryDropTree::dragEnterEvent(QDragEnterEvent* event)
{
    // Only this tree's own rows: a file dragged in from the desktop is an
    // attachment, and that is the right column's business.
    if (event->source() == this) {
        event->accept();
        return;
    }
    event->ignore();
}

void DocumentLibraryDropTree::dragMoveEvent(QDragMoveEvent* event)
{
    Where                  where = Where::On;
    const QTreeWidgetItem* onto  = rowAt(event->position().toPoint(), &where);
    const QTreeWidgetItem* dragged = currentItem();

    if (!m_allow || onto == nullptr || dragged == nullptr || !m_allow(dragged, onto, where)) {
        // §8: refused while the pointer is here, which is what makes Qt draw
        // the "no" cursor.
        event->ignore();
        return;
    }
    event->acceptProposedAction();
}

void DocumentLibraryDropTree::dropEvent(QDropEvent* event)
{
    Where                  where = Where::On;
    const QTreeWidgetItem* onto  = rowAt(event->position().toPoint(), &where);

    // Never QTreeWidget::dropEvent: it would move the row in the widget, and
    // the next reload — reading the database, which has not changed — would
    // silently put it back.
    if (dropOnto(currentItem(), onto, where)) {
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}

bool DocumentLibraryDropTree::dropOnto(const QTreeWidgetItem* dragged,
                                       const QTreeWidgetItem* onto, Where where)
{
    if (!m_allow || !m_perform || dragged == nullptr || onto == nullptr) {
        return false;
    }
    if (!m_allow(dragged, onto, where)) {
        return false;
    }
    m_perform(dragged, onto, where);
    return true;
}

void DocumentLibraryDropTree::mousePressEvent(QMouseEvent* event)
{
    m_pressedUnselectable = nullptr;

    QTreeWidgetItem* item = itemAt(event->position().toPoint());
    if (item != nullptr && !item->flags().testFlag(Qt::ItemIsSelectable)) {
        // **Not passed on to QTreeWidget** (documents-editor-fixes-spec.md
        // §2.1). Qt moves the current row onto whatever was pressed, even a
        // row it will not select, and the library reads "the current row
        // stands for nothing" as "no document is open" — so pressing
        // "+ Add section" shut the manual it belongs to and rebuilt the
        // tree, which is what the developer saw as "the first click only
        // selects the document".
        //
        // Swallowing the press also keeps this row from starting a drag,
        // which is right: it is a button, not a thing that can be moved.
        m_pressedUnselectable = item;
        event->accept();
        return;
    }

    QTreeWidget::mousePressEvent(event);
}

void DocumentLibraryDropTree::mouseReleaseEvent(QMouseEvent* event)
{
    QTreeWidgetItem* pressed = m_pressedUnselectable;
    m_pressedUnselectable    = nullptr;

    if (pressed != nullptr) {
        event->accept();
        // Only when the pointer is still on the row it went down on — what a
        // button means by "clicked". Emitted last: a handler may rebuild the
        // tree and delete this very item.
        if (itemAt(event->position().toPoint()) == pressed) {
            emit unselectableItemClicked(pressed);
        }
        return;
    }

    QTreeWidget::mouseReleaseEvent(event);
}
