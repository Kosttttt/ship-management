#pragma once

#include "modules/documents/ui/DocumentLibraryTreeBuilder.h"

#include <QHash>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <memory>

class DocumentFilePublisher;
class DocumentFolderMoves;
class DocumentFolderRemovals;
class DocumentFolderRepository;
class DocumentLibraryTreeMenus;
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

    // How many folders and documents are directly inside one folder, for
    // the middle column.s "what.s in it" (§5). Counted from what is already
    // loaded, so it costs no query.
    void countInside(const QString& folderId, int* folders, int* documents) const;

    // The breadcrumb for what is selected (§5).
    QStringList trail() const;

    // The same for a node that is not selected — which is what a search
    // result needs, to be labelled with where it is before anybody goes
    // there.
    QStringList trailFor(const DocumentLibraryNode& node) const;

    // Publish revision… and New page, which the toolbar above the page offers
    // (documents-layout-spec.md §2.3) but which are still the tree's to carry
    // out — they cover the whole document.
    void publishRevision();
    void newPage();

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

    // Everything the menus need to know about what is selected, gathered in
    // one place so the two menus cannot be given different answers.
    DocumentLibraryTreeMenus* menus() const;
    bool                      libraryIsEditable();
    bool                      isOffice();

    DocumentFolderRepository& m_folders;
    DocumentSpaceRepository&  m_documents;
    DocumentPageRepository&   m_pages;

    // What the tree looks like, drawn from m_contents (§5).
    std::unique_ptr<DocumentLibraryTreeBuilder> m_builder;

    // Which menu applies and what its items do.
    std::unique_ptr<DocumentLibraryTreeMenus> m_menus;

    QTreeWidget* m_tree = nullptr;

    QString m_vesselId; // empty = the Company library

    // Everything the tree is showing, in the shape the builder takes it:
    // this library's folders and documents, and the pages of the one
    // document being looked at.
    DocumentLibraryTreeBuilder::Contents m_contents;

    // Which document's pages are loaded. Selecting a document is what opens
    // it, so this follows the selection rather than a second click.
    QString m_documentId;

    QHash<QString, QString> m_pageTitles; // page id → the title shown
};
