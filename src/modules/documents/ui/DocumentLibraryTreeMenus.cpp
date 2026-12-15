#include "modules/documents/ui/DocumentLibraryTreeMenus.h"

#include "modules/documents/data/DocumentPageMoves.h"
#include "modules/documents/domain/DocumentNumbering.h"
#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/ui/DocumentLibraryActions.h"
#include "modules/documents/ui/DocumentLibraryMenu.h"
#include "modules/documents/ui/DocumentLibraryTargets.h"
#include "modules/documents/ui/DocumentTreeActions.h"
#include "modules/documents/ui/DocumentTreeMenu.h"

#include <QMessageBox>
#include <QWidget>

DocumentLibraryTreeMenus::DocumentLibraryTreeMenus(
    DocumentFolderRepository& folders, DocumentFolderMoves& folderMoves,
    DocumentFolderRemovals& folderRemovals, DocumentSpaceRepository& documents,
    DocumentSpaceWrites& documentWrites, DocumentStandardFolderApplier& standardFolders,
    DocumentStandardFolders& standardStructure, DocumentPageRepository& pages,
    DocumentPageMoves& pageMoves, DocumentPageRemovals& pageRemovals,
    DocumentRevisionStore& revisions, DocumentPublisher& publisher,
    LookupItemRepository& lookups, DocumentCreation& creation, QWidget* parent)
    : QObject(parent)
    , m_pageMoves(pageMoves)
    , m_libraryActions(std::make_unique<DocumentLibraryActions>(
          folders, folderMoves, folderRemovals, documents, documentWrites, pages, pageRemovals,
          standardFolders, standardStructure, creation, parent))
    , m_pageActions(std::make_unique<DocumentTreeActions>(
          pages, pageMoves, pageRemovals, revisions, publisher, lookups, parent,
          // The Publish revision… dialog's per-page Compare. Passed straight
          // out as a signal, because reading a page to compare it is the
          // screen's job and not a menu's (document-history-spec §4.1).
          [this](const QString& pageId) { emit compareWithPublishedRequested(pageId); }))
    , m_parent(parent)
    , m_references(parent)
{
    m_libraryMenu = new DocumentLibraryMenu(this);
    // A QWidget parent, which is what DocumentTreeMenu takes: its actions
    // belong to the screen the menu pops up over.
    m_pageMenu = new DocumentTreeMenu(parent);
}

DocumentLibraryTreeMenus::~DocumentLibraryTreeMenus() = default;

bool DocumentLibraryTreeMenus::popupLibraryMenu(const Context& context,
                                                const QPoint&  globalPosition)
{
    m_libraryMenu->update(context.node, context.editable, context.vesselId.isEmpty(),
                          context.isOffice);

    // Each item is connected for the length of this call only, so it acts on
    // the state that was passed in rather than on whatever a member happened
    // to hold. QMenu::exec() blocks, so "the length of this call" is exactly
    // the length of the menu being open.
    bool changed = false;

    // A list rather than seven named variables: they are disconnected
    // together and nothing tells them apart.
    QList<QMetaObject::Connection> connections;

    // Each item calls the one implementation §3's buttons call, so the two
    // ways in cannot drift apart (documents-discoverability-spec.md §2).
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::newFolderRequested, this,
                           [&] { changed = createFolder(context); });
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::newDocumentRequested, this,
                           [&](SpaceKind kind) { changed = createDocument(context, kind); });
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::renameRequested, this,
                           [&] { changed = rename(context); });
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::moveRequested, this,
                           [&] { changed = moveTo(context); });
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::deleteRequested, this,
                           [&] { changed = remove(context); });
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::applyStandardFoldersRequested,
                           this, [&] { changed = applyStandardFolders(context); });
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::standardFoldersRequested, this,
                           [&] { changed = editStandardStructure(); });

    m_libraryMenu->popupAt(m_parent, globalPosition);

    for (const QMetaObject::Connection& connection : connections) {
        disconnect(connection);
    }

    if (changed) {
        emit libraryChanged();
    }
    return changed;
}

bool DocumentLibraryTreeMenus::popupPageMenu(const Context& context,
                                             const QPoint& globalPosition, bool onAPage)
{
    bool withdrawing = false;
    if (onAPage) {
        for (const DocumentPage& page : context.contents.pages) {
            if (page.id == context.node.id) {
                withdrawing = page.withdrawPending;
            }
        }
    }

    // §3.2: the menu and everything it opens use the same word for this
    // document's children. Here rather than in each lambda below: this is
    // the one function through which every page action is reached.
    m_pageActions->setDocumentKind(context.currentDocument.kind);

    m_pageMenu->update(/*hasSpace=*/true, onAPage, context.editable, withdrawing,
                       context.currentDocument.kind);

    // §2: Copy reference on a tree row. The number is computed from the
    // pages already in hand — the same DocumentNumbering the page header
    // and the outline ask, so the three cannot disagree about what §4.3
    // is. A document row cites the document, which is what an empty number
    // gives.
    m_references.setDocument(context.currentDocument);
    m_references.setPart(onAPage ? DocumentNumbering::forPage(context.contents.pages,
                                                              context.currentDocument.kind,
                                                              context.node.id)
                                 : QString(),
                         onAPage ? context.pageTitles.value(context.node.id) : QString());

    bool changed = false;

    QList<QMetaObject::Connection> connections;
    connections << connect(m_pageMenu, &DocumentTreeMenu::menuBuilding, this,
                           [this](QMenu* menu) { m_references.addItemTo(menu); });
    connections << connect(m_pageMenu, &DocumentTreeMenu::newPageHere, this,
                                 [&] { changed = createPage(context, /*asChild=*/false); });
    connections << connect(m_pageMenu, &DocumentTreeMenu::newChildPage, this,
                                  [&] { changed = createPage(context, /*asChild=*/true); });
    connections << connect(m_pageMenu, &DocumentTreeMenu::deleteRequested, this, [&] {
        changed = m_pageActions->deleteOrWithdraw(context.currentDocument, context.node.id,
                                                  context.pageTitles.value(context.node.id));
    });
    connections << connect(m_pageMenu, &DocumentTreeMenu::undoWithdrawRequested, this,
                              [&] { changed = m_pageActions->undoWithdraw(context.node.id); });
    connections << connect(m_pageMenu, &DocumentTreeMenu::moveToRequested, this, [&] {
        changed = m_pageActions->moveTo(context.node.id, context.contents.pages,
                                        context.pageTitles);
    });
    connections << connect(m_pageMenu, &DocumentTreeMenu::moveUpRequested, this, [&] {
        changed = m_pageMoves.moveUp(context.node.id);
        if (!changed) {
            QMessageBox::warning(
                m_parent,
                tr("Could not move the %1")
                    .arg(DocumentWords::child(context.currentDocument.kind)),
                m_pageMoves.errorString());
        }
    });
    connections << connect(m_pageMenu, &DocumentTreeMenu::moveDownRequested, this, [&] {
        changed = m_pageMoves.moveDown(context.node.id);
        if (!changed) {
            QMessageBox::warning(
                m_parent,
                tr("Could not move the %1")
                    .arg(DocumentWords::child(context.currentDocument.kind)),
                m_pageMoves.errorString());
        }
    });

    m_pageMenu->popupAt(m_parent, globalPosition, onAPage);

    for (const QMetaObject::Connection& connection : connections) {
        disconnect(connection);
    }

    return changed;
}

bool DocumentLibraryTreeMenus::popupFor(const Context& context, const QPoint& globalPosition)
{
    if (context.node.isPage()) {
        return popupPageMenu(context, globalPosition, /*onAPage=*/true);
    }

    // On a document that holds pages, the page menu is the one that applies:
    // New page is how the first page of a new manual is made.
    if (context.node.isDocument() && context.currentDocument.hasPages()) {
        return popupPageMenu(context, globalPosition, /*onAPage=*/false);
    }

    return popupLibraryMenu(context, globalPosition);
}

bool DocumentLibraryTreeMenus::createPage(const Context& context, bool asChild)
{
    // A page beside the selected one shares its parent; a child page goes
    // under it. On a document, both make a page at the top of it.
    QString parentId;
    if (context.node.isPage()) {
        if (asChild) {
            parentId = context.node.id;
        } else {
            for (const DocumentPage& page : context.contents.pages) {
                if (page.id == context.node.id) {
                    parentId = page.parentId;
                    break;
                }
            }
        }
    }

    // §5: "the same happens for New section / New page from the toolbar and
    // the menu: the new item opens in edit mode with the title selected."
    QString pageId;
    if (!m_pageActions->createPage(context.currentDocument, parentId, &pageId)) {
        return false;
    }
    if (!pageId.isEmpty()) {
        emit openForEditingRequested(context.currentDocument.id, pageId);
    }
    return true;
}

bool DocumentLibraryTreeMenus::publishRevision(const DocumentSpace& document)
{
    return m_pageActions->publishManual(document);
}

bool DocumentLibraryTreeMenus::createFolder(const Context& context)
{
    const DocumentLibraryTargets targets = DocumentLibraryTargets::forSelection(
        context.node, context.contents, context.pageTitles);
    return m_libraryActions->createFolder(context.vesselId, targets.folderId);
}

bool DocumentLibraryTreeMenus::createDocument(const Context& context, SpaceKind kind)
{
    const DocumentLibraryTargets targets = DocumentLibraryTargets::forSelection(
        context.node, context.contents, context.pageTitles);

    QString documentId;
    QString pageId;
    // §4: `kind` preselects in the dialog; the folder's name is its
    // heading, so the reader can see where the document is about to go.
    if (!m_libraryActions->createDocument(context.vesselId, targets.folderId, kind,
                                          &documentId, &pageId, targets.folderName)) {
        return false;
    }

    // §5: a Manual or a Collection arrives with one section, which is then
    // opened for editing with its title selected. A File document has none,
    // and is unchanged — it opens its upload as before.
    if (!pageId.isEmpty()) {
        emit openForEditingRequested(documentId, pageId);
    }
    return true;
}

bool DocumentLibraryTreeMenus::rename(const Context& context)
{
    return m_libraryActions->rename(context.node,
                                    context.contents.nameOf(context.node, context.pageTitles));
}

bool DocumentLibraryTreeMenus::moveTo(const Context& context)
{
    return m_libraryActions->moveTo(context.node, context.contents.folders);
}

bool DocumentLibraryTreeMenus::remove(const Context& context)
{
    return m_libraryActions->remove(context.node,
                                    context.contents.nameOf(context.node, context.pageTitles));
}

bool DocumentLibraryTreeMenus::applyStandardFolders(const Context& context)
{
    return m_libraryActions->applyStandardFolders(context.vesselId);
}

bool DocumentLibraryTreeMenus::editStandardStructure()
{
    return m_libraryActions->editStandardStructure();
}
