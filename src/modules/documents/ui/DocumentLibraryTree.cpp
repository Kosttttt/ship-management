#include "modules/documents/ui/DocumentLibraryTree.h"

#include "modules/documents/data/DocumentFolderRepository.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/ui/DocumentLibraryReader.h"
#include "modules/documents/ui/DocumentLibrarySelection.h"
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
    , m_reader(std::make_unique<DocumentLibraryReader>(folders, documents, pages, this))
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

    // §5: which row is current, and what happens to it. After the widget,
    // because it holds a pointer to it.
    m_selection = std::make_unique<DocumentLibrarySelection>(m_tree);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_tree, 1);

    connect(m_tree, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem* current, QTreeWidgetItem*) { rowSelected(current); });
    connect(m_tree, &DocumentLibraryDropTree::unselectableItemClicked, this,
            &DocumentLibraryTree::addRowPressed);

    connect(m_tree, &QTreeWidget::customContextMenuRequested, this,
            &DocumentLibraryTree::showContextMenu);

    // documents-editor-redesign-spec.md §8: drag and drop. The rules and the
    // moves are DocumentLibraryDrops', which gives them to the tree itself
    // (documents-editor-fixes-spec.md §4); the tree only reports the
    // gesture, and this says what a read-only library is and what to do
    // once a drop has been written.
    m_drops->install(
        m_tree, this, [this] { return m_editable; },
        [this] {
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
                m_selection->openOnceDrawn(documentId, pageId);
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
    m_editable = m_reader->mayEdit(m_vesselId);
    m_isOffice = m_reader->isOffice();

    m_contents = m_reader->read(m_vesselId, m_documentId, m_showArchived);

    drawRows(previous);

    // **When nothing is open yet, the restored selection decides what is**
    // — the rebuild above selected a row with the tree's signals blocked,
    // so nothing else will. The rule itself, and why it matters, is
    // DocumentLibraryNode::owningDocumentId().
    //
    // Only when nothing is open: selectPage() has already said which
    // document to open, and following the row left by the *previous*
    // selection would undo that. One extra pass at most.
    const DocumentLibraryNode now = selectedNode();
    m_selection->nowShowing(now);
    if (m_documentId.isEmpty()) {
        const QString open = now.owningDocumentId();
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

// The rows themselves. Out of reload(), which was over CLAUDE.md §9's forty
// lines doing this as well as deciding which document is open.
void DocumentLibraryTree::drawRows(const DocumentLibraryNode& previous)
{
    // Blocked while rebuilding: otherwise every item added would announce a
    // selection, and the screen would read ten pages to show one.
    {
        const QSignalBlocker blocker(m_tree);
        m_builder->fill(m_tree, m_contents, &m_pageTitles, &m_documentRevisions);

        DocumentLibraryTreeBuilder::restoreSelection(m_tree, previous);
        m_filter.applyToAll(m_tree);
    }

    // Reported once, not once per row: a tree that stopped to complain about
    // every page would be unusable.
    if (!m_builder->errorString().isEmpty()) {
        QMessageBox::warning(this, tr("Could not read part of the library"),
                             m_builder->errorString());
    }
}

// §5: "after creating, the tree selects that section/page and it opens in
// edit mode with the title selected." The request itself is remembered by
// DocumentLibrarySelection, which clears it as it hands it over.
void DocumentLibraryTree::flushPendingOpen()
{
    QString documentId;
    QString pageId;
    if (!m_selection->takeRequestedOpen(&documentId, &pageId)) {
        return;
    }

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
    return m_selection->current();
}

DocumentSpace DocumentLibraryTree::currentDocument() const
{
    return m_contents.documentById(m_documentId);
}

void DocumentLibraryTree::select(const QString& id, bool)
{
    m_selection->selectById(id);
}

bool DocumentLibraryTree::selectAdjacentPage(bool forwards)
{
    return m_selection->selectAdjacentPage(forwards);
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
    m_filter.setText(text);
    m_filter.applyToAll(m_tree);
}

void DocumentLibraryTree::rowSelected(QTreeWidgetItem* current)
{
    // **No row is not a choice**: Qt drops the current row while it finishes
    // laying out a rebuilt tree, and that is not the reader choosing
    // nothing. DocumentLibrarySelection puts it back and says why.
    if (current == nullptr) {
        m_selection->putTheDroppedRowBack();
        return;
    }

    const DocumentLibraryNode node = DocumentLibraryTreeBuilder::nodeOf(current);

    const QString document = node.owningDocumentId();
    if (document != m_documentId) {
        m_documentId = document;
        reload(); // which announces the selection itself
        return;
    }
    emit nodeSelected(node);
}

void DocumentLibraryTree::addRowPressed(QTreeWidgetItem* item)
{
    const QString documentId = DocumentLibraryTreeBuilder::addRowDocumentId(item);
    if (documentId.isEmpty()) {
        return;
    }
    // Through exactly the code the overview button uses: select the
    // document, then ask for another child of it.
    select(documentId, /*isFolder=*/false);
    m_actions->newChild();
}
