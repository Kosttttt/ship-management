#pragma once

#include "modules/documents/ui/DocumentLibraryDropTree.h"

#include <QString>

#include <functional>

class DocumentFolderMoves;
class DocumentPageMoves;
class DocumentSpaceWrites;
class QTreeWidgetItem;
class QWidget;

// **What a drop in the library tree is allowed to do, and what it does**
// (documents-editor-redesign-spec.md §8).
//
// `DocumentLibraryDropTree` reports the gesture; this answers it. The three
// moves §8 asks for, and nothing else:
//
//  - **reorder** sections or pages inside one document, by dropping between
//    two rows — the numbering of §4 is computed from the order, so it
//    follows by itself with nothing to update;
//  - **re-parent** a section under another section of the same document, by
//    dropping on it;
//  - **move** a document or a folder into another folder of the same library.
//
// Everything else is refused, and a refusal is what makes Qt show the "no"
// cursor. Two refusals are worth naming: a row may never be dropped into its
// own subtree, which would cut the branch off the tree; and nothing crosses
// from one library to another, which needs no check because the tree only
// ever holds one library at a time.
//
// **Every move is the existing move code** — `DocumentPageMoves`,
// `DocumentFolderMoves`, `DocumentSpaceWrites::moveToFolder` — as §8
// requires, so a drag is audited and refused on exactly the same terms as
// the Move to… menu item that was there before it.
class DocumentLibraryDrops
{
public:
    using Where = DocumentLibraryDropTree::Where;

    DocumentLibraryDrops(DocumentPageMoves& pageMoves, DocumentFolderMoves& folderMoves,
                         DocumentSpaceWrites& documentWrites);

    // **Gives the tree its two rules** (documents-editor-fixes-spec.md §4).
    // It was thirty lines of lambdas in DocumentLibraryTree's constructor,
    // which is this class's own subject said in another class's file.
    //
    // `isEditable` is asked on every movement of the pointer, so it must
    // be cheap — a read-only library is answered from a flag the tree
    // already holds and never by a query. `afterMove` is called once a
    // drop has been written, so the tree can rebuild from what is stored:
    // a row moved in the widget alone would be put back by the next read.
    void install(DocumentLibraryDropTree* tree, QWidget* dialogParent,
                 std::function<bool()> isEditable, std::function<void()> afterMove);

    // Whether this drop is one of the three. Asked on every movement of the
    // pointer, so it only reads the tree — no query.
    bool allows(const QTreeWidgetItem* dragged, const QTreeWidgetItem* onto,
                Where where) const;

    // Carries it out. Returns false and sets errorString() when the move
    // code refused it.
    bool perform(const QTreeWidgetItem* dragged, const QTreeWidgetItem* onto, Where where);

    QString errorString() const { return m_errorString; }

private:
    // Whether `item` sits at or beneath `maybeAncestor`.
    static bool isSelfOrBeneath(const QTreeWidgetItem* maybeAncestor,
                                const QTreeWidgetItem* item);

    // The row's place among its siblings, and how many of them there are.
    static int indexOf(const QTreeWidgetItem* item);
    static int siblingCount(const QTreeWidgetItem* item);

    // Walks the page from one position among its siblings to another, with
    // moveUp and moveDown — the only reordering the data layer offers, and
    // the one the Move up / Move down menu items already use.
    bool stepPage(const QString& pageId, int from, int to);

    DocumentPageMoves&   m_pageMoves;
    DocumentFolderMoves& m_folderMoves;
    DocumentSpaceWrites& m_documentWrites;

    QString m_errorString;
};
