#include "modules/documents/ui/DocumentLibraryTree.h"

#include "modules/documents/data/DocumentFolderRepository.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/ui/DocumentLibraryTrail.h"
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
    DocumentPageStatus& status, DocumentFilePublisher& filePublisher, QWidget* parent)
    : QWidget(parent)
    , m_folders(folders)
    , m_documents(documents)
    , m_pages(pages)
    , m_builder(std::make_unique<DocumentLibraryTreeBuilder>(revisions, status, filePublisher))
    , m_menus(std::make_unique<DocumentLibraryTreeMenus>(
          folders, folderMoves, folderRemovals, documents, documentWrites, standardFolders,
          standardStructure, pages, pageMoves, pageRemovals, revisions, publisher, this))
{
    m_tree = new QTreeWidget(this);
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
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this,
            &DocumentLibraryTree::showContextMenu);

    connect(m_menus.get(), &DocumentLibraryTreeMenus::compareWithPublishedRequested, this,
            &DocumentLibraryTree::compareWithPublishedRequested);
    connect(m_menus.get(), &DocumentLibraryTreeMenus::libraryChanged, this,
            &DocumentLibraryTree::libraryChanged);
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

void DocumentLibraryTree::reload()
{
    const DocumentLibraryNode previous = selectedNode();

    m_contents                   = DocumentLibraryTreeBuilder::Contents();
    m_contents.currentDocumentId = m_documentId;

    if (!m_folders.list(m_vesselId, &m_contents.folders)) {
        QMessageBox::warning(this, tr("Could not read the folders"), m_folders.errorString());
    }
    if (!m_documents.listIn(m_vesselId, &m_contents.documents)) {
        QMessageBox::warning(this, tr("Could not read the documents"),
                             m_documents.errorString());
    }
    if (!m_documentId.isEmpty() && !m_pages.listTree(m_documentId, &m_contents.pages)) {
        QMessageBox::warning(this, tr("Could not read the pages"), m_pages.errorString());
    }

    // Blocked while rebuilding: otherwise every item added would announce a
    // selection, and the screen would read ten pages to show one.
    {
        const QSignalBlocker blocker(m_tree);
        m_builder->fill(m_tree, m_contents, &m_pageTitles);

        // The same thing selected as before, if it is still there. Searched
        // rather than remembered during the build, because what was selected
        // may have been a page of a document that is no longer the open one.
        const QList<QTreeWidgetItem*> all = DocumentLibraryTreeBuilder::allItems(m_tree);
        QTreeWidgetItem*              restore = nullptr;
        for (QTreeWidgetItem* item : all) {
            const DocumentLibraryNode node = DocumentLibraryTreeBuilder::nodeOf(item);
            if (node.kind == previous.kind && node.id == previous.id) {
                restore = item;
                break;
            }
        }
        if (restore == nullptr && !all.isEmpty()) {
            restore = all.first();
        }
        if (restore != nullptr) {
            m_tree->setCurrentItem(restore);
        }
    }

    // Reported once, not once per row: a tree that stopped to complain about
    // every page would be unusable.
    if (!m_builder->errorString().isEmpty()) {
        QMessageBox::warning(this, tr("Could not read part of the library"),
                             m_builder->errorString());
    }

    emit nodeSelected(selectedNode());
}

DocumentLibraryTreeMenus* DocumentLibraryTree::menus() const
{
    return m_menus.get();
}

void DocumentLibraryTree::showContextMenu(const QPoint& where)
{
    // Right-clicking selects first, so every action acts on what was clicked
    // rather than on whatever was selected before.
    QTreeWidgetItem* item = m_tree->itemAt(where);
    if (item != nullptr) {
        m_tree->setCurrentItem(item);
    }

    DocumentLibraryTreeMenus::Context context;
    context.node            = selectedNode();
    context.contents        = m_contents;
    context.pageTitles      = m_pageTitles;
    context.vesselId        = m_vesselId;
    context.editable        = libraryIsEditable();
    context.isOffice        = isOffice();
    context.currentDocument = currentDocument();

    if (menus()->popupFor(context, m_tree->viewport()->mapToGlobal(where))) {
        reload();
    }
}

void DocumentLibraryTree::newPage()
{
    DocumentLibraryTreeMenus::Context context;
    context.node            = selectedNode();
    context.contents        = m_contents;
    context.currentDocument = currentDocument();

    if (menus()->createPage(context, /*asChild=*/false)) {
        reload();
    }
}

void DocumentLibraryTree::publishRevision()
{
    if (menus()->publishRevision(currentDocument())) {
        reload();
        emit published();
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

void DocumentLibraryTree::selectPage(const QString& documentId, const QString& pageId)
{
    if (documentId != m_documentId) {
        m_documentId = documentId;
        reload();
    }

    for (QTreeWidgetItem* item : DocumentLibraryTreeBuilder::allItems(m_tree)) {
        const DocumentLibraryNode node = DocumentLibraryTreeBuilder::nodeOf(item);
        if (node.isPage() && node.id == pageId) {
            m_tree->setCurrentItem(item);
            m_tree->scrollToItem(item);
            return;
        }
    }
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

void DocumentLibraryTree::countInside(const QString& folderId, int* folders,
                                      int* documents) const
{
    *folders   = 0;
    *documents = 0;
    for (const DocumentFolder& folder : m_contents.folders) {
        if (folder.parentId == folderId) {
            ++(*folders);
        }
    }
    for (const DocumentSpace& document : m_contents.documents) {
        if (document.folderId == folderId) {
            ++(*documents);
        }
    }
}
