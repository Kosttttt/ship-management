#include "modules/documents/ui/DocumentLibraryDrops.h"

#include "modules/documents/data/DocumentFolderMoves.h"
#include "modules/documents/data/DocumentPageMoves.h"
#include "modules/documents/data/DocumentSpaceWrites.h"
#include "modules/documents/ui/DocumentLibraryTreeBuilder.h"

#include <QMessageBox>
#include <QTreeWidget>
#include <QTreeWidgetItem>

DocumentLibraryDrops::DocumentLibraryDrops(DocumentPageMoves&   pageMoves,
                                           DocumentFolderMoves& folderMoves,
                                           DocumentSpaceWrites& documentWrites)
    : m_pageMoves(pageMoves)
    , m_folderMoves(folderMoves)
    , m_documentWrites(documentWrites)
{
}

bool DocumentLibraryDrops::isSelfOrBeneath(const QTreeWidgetItem* maybeAncestor,
                                           const QTreeWidgetItem* item)
{
    for (const QTreeWidgetItem* walk = item; walk != nullptr; walk = walk->parent()) {
        if (walk == maybeAncestor) {
            return true;
        }
    }
    return false;
}

int DocumentLibraryDrops::indexOf(const QTreeWidgetItem* item)
{
    if (item == nullptr) {
        return -1;
    }
    if (const QTreeWidgetItem* parent = item->parent()) {
        return parent->indexOfChild(const_cast<QTreeWidgetItem*>(item));
    }
    if (QTreeWidget* tree = item->treeWidget()) {
        return tree->indexOfTopLevelItem(const_cast<QTreeWidgetItem*>(item));
    }
    return -1;
}

int DocumentLibraryDrops::siblingCount(const QTreeWidgetItem* item)
{
    if (item == nullptr) {
        return 0;
    }
    if (const QTreeWidgetItem* parent = item->parent()) {
        return parent->childCount();
    }
    if (QTreeWidget* tree = item->treeWidget()) {
        return tree->topLevelItemCount();
    }
    return 0;
}

bool DocumentLibraryDrops::allows(const QTreeWidgetItem* dragged, const QTreeWidgetItem* onto,
                                  Where where) const
{
    if (dragged == nullptr || onto == nullptr || dragged == onto) {
        return false;
    }
    // Into its own subtree is the one refusal worth being certain of: it
    // would make a row its own ancestor and take the branch off the tree.
    if (isSelfOrBeneath(dragged, onto)) {
        return false;
    }

    const DocumentLibraryNode from = DocumentLibraryTreeBuilder::nodeOf(dragged);
    const DocumentLibraryNode to   = DocumentLibraryTreeBuilder::nodeOf(onto);

    switch (from.kind) {
    case DocumentLibraryNode::Kind::Page:
        // Within its own document only — a section of the Deck Manual has no
        // place in the Engine Manual, and its number would mean nothing
        // there.
        if (to.isPage()) {
            return to.documentId == from.documentId;
        }
        // Onto the document's own row: out to the top level of that document.
        return to.isDocument() && to.id == from.documentId && where == Where::On;

    case DocumentLibraryNode::Kind::Document:
    case DocumentLibraryNode::Kind::Folder:
        // §8: "move documents and folders between folders of the same
        // library". Between two folders is not a place for either — folders
        // are shown in name order, not in an order anybody set.
        return to.isFolder() && where == Where::On;

    case DocumentLibraryNode::Kind::None:
        break;
    }
    return false;
}

bool DocumentLibraryDrops::perform(const QTreeWidgetItem* dragged, const QTreeWidgetItem* onto,
                                   Where where)
{
    m_errorString.clear();
    if (!allows(dragged, onto, where)) {
        return false;
    }

    const DocumentLibraryNode from = DocumentLibraryTreeBuilder::nodeOf(dragged);
    const DocumentLibraryNode to   = DocumentLibraryTreeBuilder::nodeOf(onto);

    if (from.isFolder()) {
        if (!m_folderMoves.moveTo(from.id, to.id)) {
            m_errorString = m_folderMoves.errorString();
            return false;
        }
        return true;
    }

    if (from.isDocument()) {
        if (!m_documentWrites.moveToFolder(from.id, to.id)) {
            m_errorString = m_documentWrites.errorString();
            return false;
        }
        return true;
    }

    // A page. Dropped on a row: under it. Dropped between two: in that
    // place among their siblings.
    if (where == Where::On) {
        const QString newParent = to.isDocument() ? QString() : to.id;
        if (!m_pageMoves.moveTo(from.id, newParent)) {
            m_errorString = m_pageMoves.errorString();
            return false;
        }
        return true;
    }

    const bool sameParent = dragged->parent() == onto->parent();
    int        target     = indexOf(onto) + (where == Where::Below ? 1 : 0);

    if (sameParent) {
        // Taking the page out of the list shifts everything after it up by
        // one, so a drop below its own old place lands one row earlier than
        // the row count suggests.
        const int at = indexOf(dragged);
        if (at < target) {
            --target;
        }
        return stepPage(from.id, at, target);
    }

    // Another parent: re-parent first, which lands it last among its new
    // siblings (DocumentPageMoves::moveTo), then walk it up into place.
    const QTreeWidgetItem* newParent = onto->parent();
    if (!m_pageMoves.moveTo(from.id, newParent == nullptr
                                         ? QString()
                                         : DocumentLibraryTreeBuilder::nodeOf(newParent).id)) {
        m_errorString = m_pageMoves.errorString();
        return false;
    }
    return stepPage(from.id, siblingCount(onto), target);
}

bool DocumentLibraryDrops::stepPage(const QString& pageId, int from, int to)
{
    for (int at = from; at > to; --at) {
        if (!m_pageMoves.moveUp(pageId)) {
            m_errorString = m_pageMoves.errorString();
            return false;
        }
    }
    for (int at = from; at < to; ++at) {
        if (!m_pageMoves.moveDown(pageId)) {
            m_errorString = m_pageMoves.errorString();
            return false;
        }
    }
    return true;
}

void DocumentLibraryDrops::install(DocumentLibraryDropTree* tree, QWidget* dialogParent,
                                   std::function<bool()> isEditable,
                                   std::function<void()> afterMove)
{
    tree->setDropRules(
        [this, isEditable](const QTreeWidgetItem* dragged, const QTreeWidgetItem* onto,
                           Where where) {
            return isEditable() && allows(dragged, onto, where);
        },
        [this, dialogParent, afterMove](const QTreeWidgetItem* dragged,
                                        const QTreeWidgetItem* onto, Where where) {
            if (!perform(dragged, onto, where)) {
                QMessageBox::warning(dialogParent, QObject::tr("Could not move that"),
                                     errorString());
            }
            afterMove();
        });
}
