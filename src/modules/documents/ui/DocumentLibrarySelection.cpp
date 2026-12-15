#include "modules/documents/ui/DocumentLibrarySelection.h"

#include "modules/documents/ui/DocumentLibraryTreeBuilder.h"

#include <QSignalBlocker>
#include <QTreeWidget>

DocumentLibrarySelection::DocumentLibrarySelection(QTreeWidget* tree)
    : m_tree(tree)
{
}

DocumentLibraryNode DocumentLibrarySelection::current() const
{
    return DocumentLibraryTreeBuilder::nodeOf(m_tree->currentItem());
}

void DocumentLibrarySelection::selectById(const QString& id)
{
    for (QTreeWidgetItem* item : DocumentLibraryTreeBuilder::allItems(m_tree)) {
        if (DocumentLibraryTreeBuilder::nodeOf(item).id == id) {
            // **Scrolled first, selected second.** Selecting a document opens
            // it, which rebuilds the tree and deletes this very item, so
            // touching `item` afterwards reads freed memory — it crashed the
            // first time the middle column's table of contents was clicked in
            // a test. setCurrentItem scrolls to what it selects anyway, so
            // nothing is lost by the order.
            m_tree->scrollToItem(item);
            m_tree->setCurrentItem(item);
            return;
        }
    }
}

// **The next or previous row that is a page**, in the order the rows are
// drawn. itemBelow/itemAbove rather than a walk of the children, because
// they are what the reader sees: a folded document's sections are not next,
// they are not there.
bool DocumentLibrarySelection::selectAdjacentPage(bool forwards)
{
    QTreeWidgetItem* from = m_tree->currentItem();
    if (from == nullptr) {
        return false;
    }
    for (QTreeWidgetItem* at = forwards ? m_tree->itemBelow(from) : m_tree->itemAbove(from);
         at != nullptr; at = forwards ? m_tree->itemBelow(at) : m_tree->itemAbove(at)) {
        if (DocumentLibraryTreeBuilder::nodeOf(at).isPage()) {
            m_tree->setCurrentItem(at);
            return true;
        }
    }
    return false;
}

void DocumentLibrarySelection::nowShowing(const DocumentLibraryNode& node)
{
    m_shown = node;
}

bool DocumentLibrarySelection::putTheDroppedRowBack()
{
    if (m_shown.isNone()) {
        return false;
    }
    QTreeWidgetItem* row = DocumentLibraryTreeBuilder::rowFor(m_tree, m_shown);
    if (row == nullptr) {
        return false;
    }
    const QSignalBlocker blocker(m_tree); // nothing changed, so nothing to say
    m_tree->setCurrentItem(row);
    return true;
}

void DocumentLibrarySelection::openOnceDrawn(const QString& documentId, const QString& pageId)
{
    m_openDocumentId = documentId;
    m_openPageId     = pageId;
}

bool DocumentLibrarySelection::takeRequestedOpen(QString* documentId, QString* pageId)
{
    if (m_openPageId.isEmpty()) {
        return false;
    }
    *documentId = m_openDocumentId;
    *pageId     = m_openPageId;
    m_openDocumentId.clear();
    m_openPageId.clear();
    return true;
}
