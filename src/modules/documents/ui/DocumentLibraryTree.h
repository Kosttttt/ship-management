#pragma once

#include "modules/documents/ui/DocumentLibraryTargets.h"
#include "modules/documents/ui/DocumentLibraryTreeBuilder.h"
#include "modules/documents/ui/DocumentLibraryTreeMenus.h"

#include <QHash>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <memory>

class DocumentFilePublisher;
class DocumentFolderMoves;
class DocumentFolderRemovals;
class DocumentFolderRepository;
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
class QTreeWidget;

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
                        DocumentFilePublisher& filePublisher, QWidget* parent = nullptr);

    // Out of line: the builder and the menus are types this header only
    // names.
    ~DocumentLibraryTree() override;

    // Which library to show. An empty vesselId is the Company library, which
    // is a real answer rather than "none".
    void setLibrary(const QString& vesselId);

    // Re-reads everything, keeping the selection by id.
    void reload();

    DocumentLibraryNode selectedNode() const;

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
    int documentRevision(const QString& documentId) const
    {
        return m_documentRevisions.value(documentId, 0);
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

private:
    void showContextMenu(const QPoint& where);

    // Which menu applies to what was clicked.
    DocumentLibraryTreeMenus* menus() const;

    // Asked of the repository, once per reload, and kept in m_editable /
    // m_isOffice.
    bool libraryIsEditable();
    bool isOffice();

    DocumentFolderRepository& m_folders;
    DocumentSpaceRepository&  m_documents;
    DocumentPageRepository&   m_pages;

    // What the tree looks like, drawn from m_contents (§5).
    std::unique_ptr<DocumentLibraryTreeBuilder> m_builder;

    // Which menu applies and what its items do.
    std::unique_ptr<DocumentLibraryTreeMenus> m_menus;

    // What those items, §3's buttons and the middle column all do.
    std::unique_ptr<DocumentLibraryTreeActions> m_actions;

    QTreeWidget* m_tree = nullptr;

    QString m_vesselId; // empty = the Company library

    // Everything the tree is showing, in the shape the builder takes it:
    // this library's folders and documents, and the pages of the one
    // document being looked at.
    DocumentLibraryTreeBuilder::Contents m_contents;

    // Which document's pages are loaded. Selecting a document is what opens
    // it, so this follows the selection rather than a second click.
    QString m_documentId;

    QHash<QString, QString> m_pageTitles;       // page id → the title shown
    QHash<QString, int>     m_documentRevisions; // document id → Rev N, 0 = none

    // The two permission answers, refreshed with the tree rather than asked
    // again for every repaint of the toolbar (§4 of the library spec).
    bool m_editable = false;
    bool m_isOffice = false;
};
