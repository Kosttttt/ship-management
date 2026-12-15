#pragma once

#include "modules/documents/ui/DocumentLibraryNode.h"

#include <QString>

class QTreeWidget;
class QTreeWidgetItem;

// **Which row of the library is current, and what happens to it**
// (documents-polish-before-import-spec.md §5).
//
// Split out of DocumentLibraryTree, which was 357 lines doing six jobs. Five
// of them already had classes of their own — the filter, the drops, the
// menus, reading the library, the trail — and the tree only wired them
// together. The sixth did not: the selection. It had state of its own
// (what the screen was last told it was showing, and a section created a
// moment ago that is waiting to be opened) and three awkward rules, and it
// was spread through reload(), rowSelected() and flushPendingOpen().
//
// It is a job of its own, and not the tree's: drawing the library as rows is
// one thing, and deciding which row the keyboard is on after Qt has thrown
// the selection away is another. Both of this class's hard rules are there
// because a bug was found on screen, and both are written down below.
//
// No QObject: it holds no signals and no children. The tree owns one.
class DocumentLibrarySelection
{
public:
    explicit DocumentLibrarySelection(QTreeWidget* tree);

    // What is selected now, or a node that `isNone()`.
    DocumentLibraryNode current() const;

    // Selects whichever row carries this id. Matched on the id alone: every
    // id in this database is a UUID (CLAUDE.md §6.1), so a folder's can never
    // be a document's, and the caller does not have to say which it has.
    void selectById(const QString& id);

    // §3's Ctrl+PageDown / Ctrl+PageUp: the next or previous row that is a
    // page, in the order the rows are drawn. False at either end, so the
    // caller can leave the key to Qt when there was nowhere to go.
    bool selectAdjacentPage(bool forwards);

    // What the tree has just finished drawing and announcing. Remembered for
    // the repair below, which is the only thing that can say what the row
    // *was* once Qt has dropped it.
    void nowShowing(const DocumentLibraryNode& node);

    // **No row is not a choice** (documents-editor-fixes-spec.md §2.10).
    // A rebuild empties the tree, and the view finishes laying itself out on
    // the next turn of the event loop — after the signal block is lifted —
    // dropping the current row as it goes. Taken for a selection, that
    // cleared the open document and reloaded with nothing open, which fell
    // back to the library's first row: on screen, clicking a File document
    // while a section was open landed on that section's manual instead.
    //
    // Put back, not merely ignored, or the highlight and the keyboard's place
    // are lost. Returns false when the row has genuinely gone — deleted — in
    // which case the reload that deleted it has already said what to show.
    bool putTheDroppedRowBack();

    // **The create-then-open handshake.** The menus report a new section's id
    // before anything has reloaded, so the row is not on screen yet; it is
    // remembered here and taken once the tree is drawn.
    void openOnceDrawn(const QString& documentId, const QString& pageId);

    // Takes the remembered request, leaving nothing behind. False when there
    // is none.
    //
    // Cleared **as it is taken**, not after it is acted on: selecting the
    // page reloads when its document is not the one already loaded, and a
    // request still sitting here would be taken again by that reload, once
    // per recursion, for ever.
    bool takeRequestedOpen(QString* documentId, QString* pageId);

private:
    QTreeWidget* m_tree = nullptr;

    // What reload() last told the screen it was showing.
    DocumentLibraryNode m_shown;

    QString m_openDocumentId;
    QString m_openPageId;
};
