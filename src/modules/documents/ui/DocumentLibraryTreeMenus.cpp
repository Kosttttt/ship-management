#include "modules/documents/ui/DocumentLibraryTreeMenus.h"

#include "modules/documents/data/DocumentPageMoves.h"
#include "modules/documents/ui/DocumentLibraryActions.h"
#include "modules/documents/ui/DocumentLibraryMenu.h"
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
    DocumentRevisionStore& revisions, DocumentPublisher& publisher, QWidget* parent)
    : QObject(parent)
    , m_pageMoves(pageMoves)
    , m_libraryActions(std::make_unique<DocumentLibraryActions>(
          folders, folderMoves, folderRemovals, documents, documentWrites, pages, pageRemovals,
          standardFolders, standardStructure, parent))
    , m_pageActions(std::make_unique<DocumentTreeActions>(
          pages, pageMoves, pageRemovals, revisions, publisher, parent,
          // The Publish revision… dialog's per-page Compare. Passed straight
          // out as a signal, because reading a page to compare it is the
          // screen's job and not a menu's (document-history-spec §4.1).
          [this](const QString& pageId) { emit compareWithPublishedRequested(pageId); }))
    , m_parent(parent)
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

    // The folder the new thing goes inside: the selected folder, or the
    // library's top level when a folder is not what was clicked.
    const QString inside = context.node.isFolder() ? context.node.id : QString();
    const QString name   = context.contents.nameOf(context.node, context.pageTitles);

    connections << connect(m_libraryMenu, &DocumentLibraryMenu::newFolderRequested, this,
                           [&] { changed = m_libraryActions->createFolder(context.vesselId,
                                                                          inside); });
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::newDocumentRequested, this,
                           [&](SpaceKind kind) {
                               changed = m_libraryActions->createDocument(context.vesselId,
                                                                          inside, kind);
                           });
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::renameRequested, this,
                           [&] { changed = m_libraryActions->rename(context.node, name); });
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::moveRequested, this, [&] {
        changed = m_libraryActions->moveTo(context.node, context.contents.folders);
    });
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::deleteRequested, this,
                           [&] { changed = m_libraryActions->remove(context.node, name); });
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::applyStandardFoldersRequested,
                           this, [&] {
                               changed =
                                   m_libraryActions->applyStandardFolders(context.vesselId);
                           });
    connections << connect(m_libraryMenu, &DocumentLibraryMenu::standardFoldersRequested, this,
                           [&] { changed = m_libraryActions->editStandardStructure(); });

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

    m_pageMenu->update(/*hasSpace=*/true, onAPage, context.editable, withdrawing);

    bool changed = false;

    QList<QMetaObject::Connection> connections;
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
            QMessageBox::warning(m_parent, tr("Could not move the page"),
                                 m_pageMoves.errorString());
        }
    });
    connections << connect(m_pageMenu, &DocumentTreeMenu::moveDownRequested, this, [&] {
        changed = m_pageMoves.moveDown(context.node.id);
        if (!changed) {
            QMessageBox::warning(m_parent, tr("Could not move the page"),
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

    return m_pageActions->createPage(context.currentDocument, parentId);
}

bool DocumentLibraryTreeMenus::publishRevision(const DocumentSpace& document)
{
    return m_pageActions->publishManual(document);
}
