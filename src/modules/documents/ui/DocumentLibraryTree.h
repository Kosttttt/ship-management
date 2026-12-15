#pragma once

#include "modules/documents/ui/DocumentLibraryTargets.h"
#include "modules/documents/ui/DocumentLibraryTreeBuilder.h"
#include "modules/documents/ui/DocumentLibraryTreeFilter.h"
#include "modules/documents/ui/DocumentLibraryTreeMenus.h"

#include <QHash>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <memory>

class DocumentCreation;
class DocumentFilePublisher;
class LookupItemRepository;
class DocumentFolderMoves;
class DocumentFolderRemovals;
class DocumentFolderRepository;
class DocumentLibraryReader;
class DocumentLibraryTreeActions;
class DocumentPageMoves;
class DocumentPageRemovals;
class DocumentPageRepository;
class DocumentPageStatus;
class DocumentPublisher;
class DocumentRevisionStore;
class DocumentSpaceRepository;
class DocumentSpaceWrites;
class DocumentStandardFolderApplier;
class DocumentStandardFolders;
class QPoint;
class DocumentLibraryDrops;
class DocumentLibrarySelection;
class DocumentLibraryDropTree;

// **One tree**: folders → documents → the chapters and sections of a Manual
// or the pages of a Collection (document-library-spec.md §5).
//
// It replaces DocumentTreePanel, which showed the pages of one space, and the
// list half of DocumentSpacePanel. One tree rather than two panels because
// that is how a library reads: the developer's own is nested and mixed, and a
// drop-down of spaces above a tree of pages could not show a manual inside a
// folder at all.
//
// **The pages of one document at a time.** Folders and documents are always
// loaded; a document's pages are loaded when it is the document being looked
// at. Loading every page of every document would be a revision query and an
// attachment query for each of them on every reload — and a reload happens
// after every edit.
//
// What it is drawn from is DocumentLibraryTreeBuilder, and what the
// right-click menus do is DocumentLibraryTreeMenus. This class holds the
// selection and the reload, which is what everything else asks it for.
class DocumentLibraryTree : public QWidget
{
    Q_OBJECT

public:
    DocumentLibraryTree(DocumentFolderRepository& folders, DocumentFolderMoves& folderMoves,
                        DocumentFolderRemovals&        folderRemovals,
                        DocumentSpaceRepository&       documents,
                        DocumentSpaceWrites&           documentWrites,
                        DocumentStandardFolderApplier& standardFolders,
                        DocumentStandardFolders&       standardStructure,
                        DocumentPageRepository& pages, DocumentPageMoves& pageMoves,
                        DocumentPageRemovals& pageRemovals, DocumentRevisionStore& revisions,
                        DocumentPublisher& publisher, DocumentPageStatus& status,
                        DocumentFilePublisher& filePublisher, LookupItemRepository& lookups,
                        DocumentCreation& creation, QWidget* parent = nullptr);

    // Out of line: the builder and the menus are types this header only
    // names.
    ~DocumentLibraryTree() override;

    // Which library to show. An empty vesselId is the Company library, which
    // is a real answer rather than "none".
    void setLibrary(const QString& vesselId);

    // Re-reads everything, keeping the selection by id.
    void reload();

    // **§8's filter box**: narrows the tree to the rows whose words contain
    // this text, with their parents left visible so a match can be seen in
    // its place. An empty text shows everything again.
    //
    // Hiding rows rather than re-reading: the filter answers while the
    // reader types, and a query per keystroke on a library of several
    // hundred documents would not. The words it matches are the ones on
    // screen, numbers included, which is what §8 asks for.
    void applyFilter(const QString& text);

    // §3.5: whether withdrawn documents are in the tree at all. Remembered
    // by the toolbar that offers it, not here — this only shows what it is
    // told to show, and reloads when told something different.
    void setShowArchived(bool shown);

    DocumentLibraryNode selectedNode() const;

    // **A row was selected.** Selecting a document loads its pages, which
    // is how a document is "opened" — there is no second click for it, so
    // this either rebuilds the tree with those pages in it or simply says
    // what is now selected.
    void rowSelected(QTreeWidgetItem* current);

    // **The "+ Add section" row was pressed.** It is a button, not a
    // selection (documents-editor-redesign-spec.md §8): it selects the
    // document it belongs to and creates another section in it, which is
    // what the New ▾ item and the right-click item already do.
    //
    // Reached from the tree's own `unselectableItemClicked` and **not from
    // `itemClicked`** (documents-editor-fixes-spec.md §2.1). Qt does not
    // emit that for a row it will not select, and this row is deliberately
    // unselectable, so for the whole of step 5 pressing it did nothing
    // whatsoever.
    void addRowPressed(QTreeWidgetItem* item);

    // The document the selection is in: the document itself, or the document
    // a page belongs to. An empty document for a folder.
    DocumentSpace currentDocument() const;

    // Selects a page, as a search result does — switching document if need
    // be, so a result in another document is reachable (§5).
    void selectPage(const QString& documentId, const QString& pageId);

    // Selects a folder, a document or a section by id, which is what
    // double-clicking a row of the middle column's contents list means
    // (documents-discoverability-spec.md §5). Does nothing when the id is
    // not in the tree, which is the honest answer after a delete.
    //
    // `isFolder` is what the row said it was; it is not needed to find the
    // row, because every id here is a UUID, and it is kept so the caller
    // reads as saying what it double-clicked.
    void select(const QString& id, bool isFolder);

    // **The next or previous section**, for §3's Ctrl+PageDown and
    // Ctrl+PageUp (documents-polish-before-import-spec.md). Walks the rows
    // as they are drawn and stops at the next one that is a page, so a
    // reader works through a manual in the order it is written, nesting
    // and all. Does nothing at either end, which is the honest answer.
    //
    // Here because the order of the sections *is* the tree — it is the one
    // place that knows what follows what, folds included.
    //
    // Returns whether it moved, so the caller can leave the key to Qt when
    // there was nowhere to go.
    bool selectAdjacentPage(bool forwards);

    // The breadcrumb for what is selected (§5).
    QStringList trail() const;

    // The same for a node that is not selected — which is what a search
    // result needs, to be labelled with where it is before anybody goes
    // there.
    QStringList trailFor(const DocumentLibraryNode& node) const;

    // **Everything §3's New ▾ and ⋯ buttons do, and what the right-click
    // menu does** — in a class of its own
    // (documents-discoverability-spec.md §2, CLAUDE.md §9). The buttons and
    // the middle column connect straight to it, so there is one
    // implementation of each action and three ways to reach it.
    DocumentLibraryTreeActions* actions() const;

    // Everything the menus and the actions need to know about what is
    // selected, gathered in one place so none of them can be given a
    // different answer.
    DocumentLibraryTreeMenus::Context contextForSelection() const;

    // Where each New item would create, and what it should therefore say
    // (§3). Read by the toolbar after every selection change.
    DocumentLibraryTargets targets() const
    {
        return DocumentLibraryTargets::forSelection(selectedNode(), m_contents, m_pageTitles);
    }

    // Answered once per reload and kept, because the toolbar asks on every
    // selection change and these are database questions.
    bool libraryEditable() const { return m_editable; }
    bool isOfficeInstallation() const { return m_isOffice; }
    bool isCompanyLibrary() const { return m_vesselId.isEmpty(); }

    // What the middle column shows for a folder and for a document (§5).
    // Both read from what is already loaded, so neither costs a query.
    const DocumentLibraryTreeBuilder::Contents& contents() const { return m_contents; }
    // **Absent** when the document has published nothing, rather than 0:
    // document-control-register-spec.md §6 makes Rev 0 the first revision of
    // every new document, so the two are no longer the same answer.
    std::optional<int> documentRevision(const QString& documentId) const
    {
        const auto found = m_documentRevisions.constFind(documentId);
        return found == m_documentRevisions.constEnd() ? std::nullopt
                                                       : std::optional<int>(*found);
    }
    QString pageTitle(const QString& pageId) const { return m_pageTitles.value(pageId); }

signals:
    void nodeSelected(const DocumentLibraryNode& node);

    // Something was published, so the middle column is stale.
    void published();

    void compareWithPublishedRequested(const QString& pageId);

    // The library's shape changed — a folder or a document was created,
    // renamed, moved or deleted — so anything showing a name is stale.
    void libraryChanged();

    // **A brand-new section is selected and should open for editing**
    // (step4-followups-spec.md §5). Emitted only once the tree has reloaded
    // and the row really is selected, so the screen can simply open the
    // editor on it.
    void openForEditing(const QString& pageId);

private:
    void showContextMenu(const QPoint& where);

    // §5: selects the brand-new section and asks the screen to open it.
    // Called at the end of reload(), because a row that is not on screen
    // yet cannot be selected.
    // The rows, filled and filtered, with the previous selection put back.
    void drawRows(const DocumentLibraryNode& previous);

    void flushPendingOpen();

    // Which menu applies to what was clicked.
    DocumentLibraryTreeMenus* menus() const;

    // Asked of the repository, once per reload, and kept in m_editable /
    // m_isOffice.

    // Reading the library out of the three repositories, and saying so
    // when part of it cannot be read (documents-editor-fixes-spec.md §4).
    std::unique_ptr<DocumentLibraryReader> m_reader;

    // What the tree looks like, drawn from m_contents (§5).
    std::unique_ptr<DocumentLibraryTreeBuilder> m_builder;

    // Which menu applies and what its items do.
    std::unique_ptr<DocumentLibraryTreeMenus> m_menus;

    // What those items, §3's buttons and the middle column all do.
    std::unique_ptr<DocumentLibraryTreeActions> m_actions;

    // §8: what a drop may do, and the existing move code that does it.
    std::unique_ptr<DocumentLibraryDrops> m_drops;

    // §5 of documents-polish-before-import-spec.md: which row is current,
    // what the screen was last told it is showing, and a section created a
    // moment ago that is waiting to be opened. A job of its own, with two
    // rules that exist because a bug was found on screen.
    std::unique_ptr<DocumentLibrarySelection> m_selection;

    DocumentLibraryDropTree* m_tree = nullptr;

    // §8's filter, which remembers what was typed so a reload can put it
    // back on the new rows (§5 of the polish round).
    DocumentLibraryTreeFilter m_filter;

    QString m_vesselId; // empty = the Company library

    // §3.5's "Show archived". Off by default: a library whose withdrawn
    // documents are all in the tree is a library nobody can read.
    bool m_showArchived = false;

    // Everything the tree is showing, in the shape the builder takes it:
    // this library's folders and documents, and the pages of the one
    // document being looked at.
    DocumentLibraryTreeBuilder::Contents m_contents;

    // Which document's pages are loaded. Selecting a document is what opens
    // it, so this follows the selection rather than a second click.
    QString m_documentId;

    QHash<QString, QString> m_pageTitles;       // page id → the title shown
    // document id → Rev N. A document with nothing published is **not in the
    // hash**, which is how "no revision" is said now that 0 is a revision.
    QHash<QString, int> m_documentRevisions;

    // The two permission answers, refreshed with the tree rather than asked
    // again for every repaint of the toolbar (§4 of the library spec).
    bool m_editable = false;
    bool m_isOffice = false;
};
