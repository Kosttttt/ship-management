#include "modules/documents/ui/DocumentLibraryTree.h"

#include "modules/documents/data/DocumentFolderRepository.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/ui/DocumentLibraryTrail.h"
#include "modules/documents/ui/DocumentLibraryDrops.h"
#include "modules/documents/ui/DocumentLibraryTreeFilter.h"
#include "modules/documents/ui/DocumentLibraryTreeActions.h"
#include "modules/documents/ui/DocumentLibraryTreeMenus.h"

#include <QMessageBox>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>

DocumentLibraryTree::DocumentLibraryTree(
    DocumentFolderRepository& folders, DocumentFolderMoves& folderMoves,
    DocumentFolderRemovals& folderRemovals, DocumentSpaceRepository& documents,
    DocumentSpaceWrites& documentWrites, DocumentStandardFolderApplier& standardFolders,
    DocumentStandardFolders& standardStructure, DocumentPageRepository& pages,
    DocumentPageMoves& pageMoves, DocumentPageRemovals& pageRemovals,
    DocumentRevisionStore& revisions, DocumentPublisher& publisher,
    DocumentPageStatus& status, DocumentFilePublisher& filePublisher,
    LookupItemRepository& lookups, DocumentCreation& creation, QWidget* parent)
    : QWidget(parent)
    , m_folders(folders)
    , m_documents(documents)
    , m_pages(pages)
    , m_builder(std::make_unique<DocumentLibraryTreeBuilder>(revisions, status, filePublisher))
    , m_menus(std::make_unique<DocumentLibraryTreeMenus>(
          folders, folderMoves, folderRemovals, documents, documentWrites, standardFolders,
          standardStructure, pages, pageMoves, pageRemovals, revisions, publisher, lookups,
          creation, this))
    , m_drops(std::make_unique<DocumentLibraryDrops>(pageMoves, folderMoves, documentWrites))
{
    m_tree = new DocumentLibraryDropTree(this);
    m_tree->setObjectName(QStringLiteral("documentLibraryTree"));
    m_tree->setHeaderHidden(true);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_tree, 1);

    connect(m_tree, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem* current, QTreeWidgetItem*) {
                const DocumentLibraryNode node = DocumentLibraryTreeBuilder::nodeOf(current);

                // Selecting a document loads its pages, which is how a
                // document is "opened" — there is no second click for it.
                const QString document =
                    node.isPage() ? node.documentId : (node.isDocument() ? node.id : QString());
                if (document != m_documentId) {
                    m_documentId = document;
                    reload(); // which announces the selection itself
                    return;
                }
                emit nodeSelected(node);
            });
    // §8: the "+ Add section" row is a button, not a selection. Pressed, it
    // selects the document it belongs to and creates another section in it,
    // which is what the New ▾ item and the right-click item already do.
    //
    // **Not `itemClicked`** (documents-editor-fixes-spec.md §2.1). Qt does
    // not emit that for a row it will not select, and this row is
    // deliberately unselectable, so for the whole of step 5 pressing it did
    // nothing whatsoever. The tree reports it instead.
    connect(m_tree, &DocumentLibraryDropTree::unselectableItemClicked, this,
            [this](QTreeWidgetItem* item) {
                const QString documentId = DocumentLibraryTreeBuilder::addRowDocumentId(item);
                if (documentId.isEmpty()) {
                    return;
                }
                // Through exactly the code the overview button uses: select
                // the document, then ask for another child of it.
                select(documentId, /*isFolder=*/false);
                m_actions->newChild();
            });

    connect(m_tree, &QTreeWidget::customContextMenuRequested, this,
            &DocumentLibraryTree::showContextMenu);

    // documents-editor-redesign-spec.md §8: drag and drop. The rules and the
    // moves are DocumentLibraryDrops'; the tree only reports the gesture.
    // A refusal has to be cheap, because it is asked on every movement of
    // the pointer, so a read-only library is answered here rather than by
    // a query.
    m_tree->setDropRules(
        [this](const QTreeWidgetItem* dragged, const QTreeWidgetItem* onto,
               DocumentLibraryDropTree::Where where) {
            return m_editable && m_drops->allows(dragged, onto, where);
        },
        [this](const QTreeWidgetItem* dragged, const QTreeWidgetItem* onto,
               DocumentLibraryDropTree::Where where) {
            if (!m_drops->perform(dragged, onto, where)) {
                QMessageBox::warning(this, tr("Could not move that"),
                                     m_drops->errorString());
            }
            // Rebuilt from what was written, never from the gesture: a row
            // moved in the widget alone would be put back by the next read.
            reload();
            emit libraryChanged();
        });

    connect(m_menus.get(), &DocumentLibraryTreeMenus::compareWithPublishedRequested, this,
            &DocumentLibraryTree::compareWithPublishedRequested);
    connect(m_menus.get(), &DocumentLibraryTreeMenus::libraryChanged, this,
            &DocumentLibraryTree::libraryChanged);

    // §5: only remembered here. The menus report the new section's id before
    // anything has reloaded, so the row is not on screen yet.
    connect(m_menus.get(), &DocumentLibraryTreeMenus::openForEditingRequested, this,
            [this](const QString& documentId, const QString& pageId) {
                m_pendingOpenDocumentId = documentId;
                m_pendingOpenPageId     = pageId;
            });

    // §3's buttons and the middle column connect to this directly; its two
    // signals are passed on as the tree's own, so nothing outside has to know
    // that an action lives in a class beside the tree rather than in it.
    // No QObject parent: the unique_ptr owns it.
    m_actions = std::make_unique<DocumentLibraryTreeActions>(*this, *m_menus);
    connect(m_actions.get(), &DocumentLibraryTreeActions::libraryChanged, this,
            &DocumentLibraryTree::libraryChanged);
    connect(m_actions.get(), &DocumentLibraryTreeActions::published, this,
            &DocumentLibraryTree::published);
}

DocumentLibraryTree::~DocumentLibraryTree() = default;

void DocumentLibraryTree::setLibrary(const QString& vesselId)
{
    m_vesselId = vesselId;
    m_documentId.clear(); // nothing open in a library just chosen
    reload();
}

bool DocumentLibraryTree::libraryIsEditable()
{
    bool editable = false;
    if (!m_documents.mayEditLibrary(m_vesselId, &editable)) {
        QMessageBox::warning(this, tr("Could not read the library"), m_documents.errorString());
        return false;
    }
    return editable;
}

bool DocumentLibraryTree::isOffice()
{
    // Only the office may change the Company library (§4), so being allowed
    // to is the same question as being the office — asked of the repository
    // rather than of the installation, so there is one answer to it.
    bool editable = false;
    return m_documents.mayEditLibrary(QString(), &editable) && editable;
}

void DocumentLibraryTree::setShowArchived(bool shown)
{
    if (m_showArchived == shown) {
        return;
    }
    m_showArchived = shown;
    reload();
}

void DocumentLibraryTree::reload()
{
    const DocumentLibraryNode previous = selectedNode();

    // Asked once here rather than on every selection change: the toolbar of
    // §3 needs both answers to decide what to grey, and both are queries.
    m_editable = libraryIsEditable();
    m_isOffice = isOffice();

    m_contents                   = DocumentLibraryTreeBuilder::Contents();
    m_contents.currentDocumentId = m_documentId;

    if (!m_folders.list(m_vesselId, &m_contents.folders)) {
        QMessageBox::warning(this, tr("Could not read the folders"), m_folders.errorString());
    }
    if (!m_documents.listIn(m_vesselId, &m_contents.documents, m_showArchived)) {
        QMessageBox::warning(this, tr("Could not read the documents"),
                             m_documents.errorString());
    }
    if (!m_documentId.isEmpty() && !m_pages.listTree(m_documentId, &m_contents.pages)) {
        QMessageBox::warning(
            this,
            tr("Could not read the %1").arg(DocumentWords::childPlural(currentDocument().kind)),
            m_pages.errorString());
    }

    // Blocked while rebuilding: otherwise every item added would announce a
    // selection, and the screen would read ten pages to show one.
    {
        const QSignalBlocker blocker(m_tree);
        m_builder->fill(m_tree, m_contents, &m_pageTitles, &m_documentRevisions);
        DocumentLibraryTreeBuilder::restoreSelection(m_tree, previous);
        DocumentLibraryTreeFilter::apply(m_tree, m_filterText);
    }

    // Reported once, not once per row: a tree that stopped to complain about
    // every page would be unusable.
    if (!m_builder->errorString().isEmpty()) {
        QMessageBox::warning(this, tr("Could not read part of the library"),
                             m_builder->errorString());
    }

    // **When nothing is open yet, the restored selection decides what is.**
    // The rebuild above selects a row with the tree's signals blocked, so
    // currentItemChanged never fires for it, and a first load has no earlier
    // selection to follow. Without this the screen could show a manual while
    // m_documentId was still empty — §1's "This document has no pages yet" on
    // a manual that had pages, because everything downstream asks
    // currentDocument() and it answered nothing.
    //
    // Only when nothing is open: selectPage() has already said which document
    // to open, and following the row left by the *previous* selection would
    // undo that. One extra pass at most, after which m_documentId is set.
    const DocumentLibraryNode now = selectedNode();
    if (m_documentId.isEmpty()) {
        const QString open = now.isPage() ? now.documentId
                             : now.isDocument() ? now.id
                                                : QString();
        if (!open.isEmpty()) {
            m_documentId = open;
            reload();
            return;
        }
    }

    emit nodeSelected(now);

    // §5, last of all: the tree is drawn and the selection settled, so a
    // section created a moment ago can now be selected and opened.
    flushPendingOpen();
}

// §5: "after creating, the tree selects that section/page and it opens in
// edit mode with the title selected."
//
// Cleared **before** selecting: selectPage() reloads when the document being
// opened is not the one already loaded, and a request still sitting here
// would be flushed again by that reload, once per recursion, for ever.
void DocumentLibraryTree::flushPendingOpen()
{
    if (m_pendingOpenPageId.isEmpty()) {
        return;
    }

    const QString documentId = m_pendingOpenDocumentId;
    const QString pageId     = m_pendingOpenPageId;
    m_pendingOpenDocumentId.clear();
    m_pendingOpenPageId.clear();

    selectPage(documentId, pageId);

    // Only when the row really is there: a section deleted between the
    // create and the reload would otherwise open an editor on nothing.
    if (selectedNode().id == pageId) {
        emit openForEditing(pageId);
    }
}

DocumentLibraryTreeMenus* DocumentLibraryTree::menus() const
{
    return m_menus.get();
}

// Everything the menus need to know about what is selected, gathered in one
// place so that the right-click menu and §3's buttons cannot be given
// different answers. Public because DocumentLibraryTreeActions asks for it.
DocumentLibraryTreeMenus::Context DocumentLibraryTree::contextForSelection() const
{
    DocumentLibraryTreeMenus::Context context;
    context.node            = selectedNode();
    context.contents        = m_contents;
    context.pageTitles      = m_pageTitles;
    context.vesselId        = m_vesselId;
    context.editable        = m_editable;
    context.isOffice        = m_isOffice;
    context.currentDocument = currentDocument();
    return context;
}

DocumentLibraryTreeActions* DocumentLibraryTree::actions() const
{
    return m_actions.get();
}

void DocumentLibraryTree::showContextMenu(const QPoint& where)
{
    // Right-clicking selects first, so every action acts on what was clicked
    // rather than on whatever was selected before.
    QTreeWidgetItem* item = m_tree->itemAt(where);
    if (item != nullptr) {
        m_tree->setCurrentItem(item);
    }

    if (menus()->popupFor(contextForSelection(), m_tree->viewport()->mapToGlobal(where))) {
        reload();
    }
}

DocumentLibraryNode DocumentLibraryTree::selectedNode() const
{
    return DocumentLibraryTreeBuilder::nodeOf(m_tree->currentItem());
}

DocumentSpace DocumentLibraryTree::currentDocument() const
{
    for (const DocumentSpace& document : m_contents.documents) {
        if (document.id == m_documentId) {
            return document;
        }
    }
    return DocumentSpace();
}

// Selects whichever row carries this id. Matched on the id alone: every id in
// this database is a UUID (CLAUDE.md §6.1), so a folder's can never be a
// document's, and the caller does not have to say which it has.
void DocumentLibraryTree::select(const QString& id, bool)
{
    for (QTreeWidgetItem* item : DocumentLibraryTreeBuilder::allItems(m_tree)) {
        if (DocumentLibraryTreeBuilder::nodeOf(item).id == id) {
            // **Scrolled first, selected second.** Selecting a document
            // opens it, which rebuilds the tree and deletes this very item,
            // so touching `item` afterwards reads freed memory — it crashed
            // the first time the middle column's table of contents was
            // clicked in a test. setCurrentItem scrolls to what it selects
            // anyway, so nothing is lost by the order.
            m_tree->scrollToItem(item);
            m_tree->setCurrentItem(item);
            return;
        }
    }
}

void DocumentLibraryTree::selectPage(const QString& documentId, const QString& pageId)
{
    if (documentId != m_documentId) {
        m_documentId = documentId; // its pages are not loaded until it is open
        reload();
    }
    select(pageId, /*isFolder=*/false);
}

QStringList DocumentLibraryTree::trail() const
{
    return trailFor(selectedNode());
}

QStringList DocumentLibraryTree::trailFor(const DocumentLibraryNode& node) const
{
    // Pure list walking over what is already loaded, so it lives beside this
    // class rather than in it (CLAUDE.md §9).
    return DocumentLibraryTrail::forNode(node, m_contents, m_pageTitles);
}

void DocumentLibraryTree::applyFilter(const QString& text)
{
    // Remembered, because a reload rebuilds every row: without this, adding
    // a section while the filter was on would show the whole library again
    // with the box still full.
    m_filterText = text;
    DocumentLibraryTreeFilter::apply(m_tree, m_filterText);
}
