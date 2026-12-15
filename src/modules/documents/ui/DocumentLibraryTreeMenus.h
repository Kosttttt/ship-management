#pragma once

#include "modules/documents/ui/DocumentLibraryTreeBuilder.h"
#include "modules/documents/ui/DocumentReferenceCopier.h"

#include <QHash>
#include <QObject>
#include <QPoint>
#include <QString>

#include <memory>

class DocumentCreation;
class DocumentFilePublisher;
class DocumentFolderMoves;
class DocumentFolderRemovals;
class DocumentFolderRepository;
class DocumentLibraryActions;
class DocumentLibraryMenu;
class DocumentPageMoves;
class DocumentPageRemovals;
class DocumentPageRepository;
class DocumentPublisher;
class DocumentRevisionStore;
class DocumentSpaceRepository;
class DocumentSpaceWrites;
class DocumentStandardFolderApplier;
class DocumentStandardFolders;
class DocumentTreeActions;
class LookupItemRepository;
class DocumentTreeMenu;
class QWidget;

// **Which right-click menu applies, and what its items do**
// (document-library-spec.md §5: "Right-click gives what applies").
//
// Split from DocumentLibraryTree, whose constructor was 135 lines of menu
// wiring (CLAUDE.md §9). The seam is a real one: the tree knows what is
// selected and how it is drawn, and this knows what may be done to it.
//
// There are two menus because there are two kinds of thing under the
// pointer: DocumentLibraryMenu for a folder or a document, and
// DocumentTreeMenu for a page — which is step 1's menu, unchanged.
//
// Every item is carried out **inside** popupFor(), because QMenu::exec()
// blocks: the state passed in is still the state when the item fires. That
// is why this takes a snapshot rather than keeping a reference to the tree.
class DocumentLibraryTreeMenus : public QObject
{
    Q_OBJECT

public:
    DocumentLibraryTreeMenus(DocumentFolderRepository& folders, DocumentFolderMoves& folderMoves,
                             DocumentFolderRemovals&        folderRemovals,
                             DocumentSpaceRepository&       documents,
                             DocumentSpaceWrites&           documentWrites,
                             DocumentStandardFolderApplier& standardFolders,
                             DocumentStandardFolders&       standardStructure,
                             DocumentPageRepository& pages, DocumentPageMoves& pageMoves,
                             DocumentPageRemovals&  pageRemovals,
                             DocumentRevisionStore& revisions, DocumentPublisher& publisher,
                             LookupItemRepository& lookups, DocumentCreation& creation,
                             QWidget* parent);

    // Out of line: the two action objects are types this header only names.
    ~DocumentLibraryTreeMenus() override;

    // What the menu needs to know to decide what applies.
    // §2's Copy reference, offered on a row of the tree. Told what it is
    // citing each time a menu opens, from the Context, which already
    // carries the document and its pages.
    DocumentReferenceCopier& references() { return m_references; }

    struct Context {
        DocumentLibraryNode                  node;
        DocumentLibraryTreeBuilder::Contents contents;
        QHash<QString, QString>              pageTitles;

        QString vesselId;        // empty = the Company library
        bool    editable = false; // may this library be changed at all (§4)
        bool    isOffice = false;

        DocumentSpace currentDocument;
    };

    // Shows the menu that applies and carries out whatever is chosen.
    // Returns true when something changed, so the tree reloads in one place.
    bool popupFor(const Context& context, const QPoint& globalPosition);

    // New page and Publish revision…, which the toolbar above the page
    // offers (documents-layout-spec.md §2.3) but which belong to the whole
    // document rather than to one page.
    bool createPage(const Context& context, bool asChild);
    bool publishRevision(const DocumentSpace& document);

    // **Each action on its own**, so that §3's New ▾ and ⋯ buttons and the
    // right-click menu reach one implementation rather than two
    // (documents-discoverability-spec.md §2). The menu's own items are
    // connected to exactly these.
    //
    // Where each one creates is DocumentLibraryTargets' answer, taken from
    // the context's selection — which is what makes "New folder in 'Office'"
    // on the button and a right-click on a section of a manual in Office put
    // the folder in the same place.
    bool createFolder(const Context& context);
    bool createDocument(const Context& context, SpaceKind kind);
    bool rename(const Context& context);
    bool moveTo(const Context& context);
    bool remove(const Context& context);
    bool applyStandardFolders(const Context& context);
    bool editStandardStructure();

signals:
    // Compare with published, asked for one page of the Publish revision…
    // dialog. Carried out by the screen, which owns the history actions.
    void compareWithPublishedRequested(const QString& pageId);

    // Something about the library's shape changed — a folder or a document
    // was created, renamed, moved or deleted — rather than only a page.
    void libraryChanged();

    // **A brand-new section or page, ready to be typed in**
    // (step4-followups-spec.md §5). Reported rather than acted on, because
    // selecting a row and opening an editor is the tree's and the screen's
    // business. The tree flushes it once it has reloaded — a row that does
    // not exist on screen yet cannot be selected.
    void openForEditingRequested(const QString& documentId, const QString& pageId);

private:
    bool popupLibraryMenu(const Context& context, const QPoint& globalPosition);
    bool popupPageMenu(const Context& context, const QPoint& globalPosition, bool onAPage);

    DocumentPageMoves& m_pageMoves;

    std::unique_ptr<DocumentLibraryActions> m_libraryActions;
    std::unique_ptr<DocumentTreeActions>    m_pageActions;

    DocumentLibraryMenu* m_libraryMenu = nullptr;
    DocumentTreeMenu*    m_pageMenu    = nullptr;

    QWidget* m_parent = nullptr;

    // §2: the Copy reference item for a tree row.
    DocumentReferenceCopier m_references;
};
