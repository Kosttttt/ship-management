#pragma once

#include "modules/documents/domain/DocumentFolder.h"
#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"
#include "modules/documents/ui/DocumentLibraryContents.h"
#include "modules/documents/ui/DocumentLibraryNode.h"

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QString>

class DocumentFilePublisher;
class DocumentPageStatus;
class DocumentRevisionStore;
class QTreeWidget;
class QTreeWidgetItem;

// Filling the library tree: folders, then the documents inside them, then the
// pages of the one document being looked at (document-library-spec.md §5).
//
// Split from DocumentLibraryTree, which was 561 lines with all of it in one
// file (CLAUDE.md §9). The seam is the one the module already uses between
// DocumentTreePanel and DocumentTreeRow: the panel knows what is selected and
// what the menus do, and this knows what the tree should look like.
//
// It also owns how a node is **stored in an item** — the two role numbers and
// the three fields — because the builder writes them and the panel reads them,
// and two copies of that encoding is how a tree starts answering with the
// wrong kind of id.
class DocumentLibraryTreeBuilder
{
    // No Q_OBJECT — it is not a widget and owns no signals — but it does put
    // two or three words on screen, so it needs tr().
    Q_DECLARE_TR_FUNCTIONS(DocumentLibraryTreeBuilder)

public:
    DocumentLibraryTreeBuilder(DocumentRevisionStore& revisions, DocumentPageStatus& status,
                              DocumentFilePublisher& filePublisher);

    // Everything the tree shows, in the order it is shown.
    // The data this class draws, in a file of its own
    // (documents-editor-fixes-spec.md §4): it knows nothing about a tree, and
    // this class was over CLAUDE.md §9's size with it inside. Kept as an
    // alias so every `DocumentLibraryTreeBuilder::Contents` reads as before.
    using Contents = DocumentLibraryContents;

    // Clears the tree and fills it. `pageTitles` is filled in as the pages
    // are drawn, so the panel can name a page without reading it again, and
    // `documentRevisions` the same way for "Rev 4" — asked once here and
    // read by the icon tooltips and by the middle column
    // (documents-discoverability-spec.md §4, §5). A document with nothing
    // published is **left out** of that hash rather than entered as 0, since
    // Rev 0 is now a revision (document-control-register-spec.md §6).
    void fill(QTreeWidget* tree, const Contents& contents,
              QHash<QString, QString>* pageTitles, QHash<QString, int>* documentRevisions);

    // What is in one item, and how to put it there.
    static DocumentLibraryNode nodeOf(const QTreeWidgetItem* item);

    // **The next or previous row that is a page**, in the order the rows
    // are drawn, for §3's Ctrl+PageDown and Ctrl+PageUp
    // (documents-polish-before-import-spec.md). Null at either end.
    //
    // itemBelow/itemAbove rather than a walk of the children, because they
    // are what the reader sees: a folded document's sections are not next,
    // they are not there.
    static QTreeWidgetItem* adjacentPageRow(QTreeWidget* tree, QTreeWidgetItem* from,
                                            bool forwards);

    // **The "+ Add section" row** (documents-editor-redesign-spec.md §8):
    // the document it would add to, or empty for every other row. Asked by
    // the tree when a row is clicked, because clicking this one is not
    // selecting anything — it is a button that happens to be a row.
    static QString addRowDocumentId(const QTreeWidgetItem* item);
    static void                markAs(QTreeWidgetItem* item, DocumentLibraryNode::Kind kind,
                                      const QString& id, const QString& documentId = QString());

    // Every item of the tree, for finding one by id.
    static QList<QTreeWidgetItem*> allItems(QTreeWidget* tree);

    // Selects whatever was selected before the rebuild, if it is still
    // there, and the first row otherwise.
    //
    // Searched rather than remembered during the build, because what was
    // selected may have been a page of a document that is no longer the open
    // one. Here rather than in the panel because finding an item by node is
    // this class's own encoding (CLAUDE.md §9).
    // The row standing for a node, or nullptr. Used both to restore a
    // selection after a rebuild and to put back a row the rebuild dropped.
    static QTreeWidgetItem* rowFor(QTreeWidget* tree, const DocumentLibraryNode& wanted);

    static void restoreSelection(QTreeWidget* tree, const DocumentLibraryNode& previous);

    QString errorString() const;

private:
    void addFolders(QTreeWidget* tree, const Contents& contents,
                    QHash<QString, QTreeWidgetItem*>* items);
    void addDocuments(QTreeWidget* tree, const Contents& contents,
                      const QHash<QString, QTreeWidgetItem*>& folderItems,
                      QHash<QString, QString>*                pageTitles,
                      QHash<QString, int>*                    documentRevisions);
    // §8's last row of an expanded document.
    void addAddRow(QTreeWidgetItem* documentItem, const DocumentSpace& document);

    void addPages(QTreeWidgetItem* documentItem, const Contents& contents,
                  QHash<QString, QString>* pageTitles);

    DocumentRevisionStore& m_revisions;
    DocumentPageStatus&    m_status;
    DocumentFilePublisher& m_filePublisher;

    // Collected while drawing rather than shown in a box per row: a tree that
    // stopped to complain about every page would be unusable, and the panel
    // shows this once.
    QString m_errorString;
};
