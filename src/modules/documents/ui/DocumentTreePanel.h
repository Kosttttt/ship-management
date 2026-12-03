#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QHash>
#include <QPoint>
#include <QString>
#include <QWidget>

#include <memory>

class DocumentPageMoves;
class DocumentPageRemovals;
class DocumentPageRepository;
class DocumentPageStatus;
class DocumentPublisher;
class DocumentRevisionStore;
class DocumentTreeActions;
class DocumentTreeMenu;
class QAction;
class QTreeWidget;
class QTreeWidgetItem;

// The page tree, bottom left (document-management-spec.md §5): New Page,
// Move up / Move down, Move to…, Delete…, and — for a Manual space — Publish
// revision…
//
// A page with unpublished changes shows a marker; a page marked for
// withdrawal is struck through (§6.3). Both are read from the page row and
// its revisions, never from a stored flag (CLAUDE.md §6.7).
class DocumentTreePanel : public QWidget
{
    Q_OBJECT

public:
    DocumentTreePanel(DocumentPageRepository& pages, DocumentPageMoves& moves,
                      DocumentPageRemovals& removals, DocumentRevisionStore& revisions,
                      DocumentPublisher& publisher, DocumentPageStatus& status,
                      QWidget* parent = nullptr);

    // Out of line because m_actions holds a type this header only names.
    ~DocumentTreePanel() override;

    // Which space the tree is showing. An empty space clears it.
    void setSpace(const DocumentSpace& space, bool editable);

    // Re-reads the tree, keeping the selection by page id.
    void reload();

    QString selectedPageId() const;

    // Selects one page by id, as a search result does
    // (document-attachments-search-spec.md §2.1). Does nothing when the page
    // is not in the tree being shown.
    void select(const QString& pageId);

    // The breadcrumb for the selected page: the space's name, then every
    // ancestor's title, then the page's own.
    QStringList trailFor(const QString& pageId) const;

    // Publish revision… — in the toolbar above the page since §2.3, but
    // still the tree's to carry out, because it covers every page of the
    // space.
    void publishRevision();

    // New page, from the [+] beside the space drop-down (§2.3). The same
    // action the right-click menu offers.
    void newPage();

signals:
    void pageSelected(const QString& pageId);

    // Something was published, so the page on the right is now stale.
    void published();

    // Revisions… on a Manual space — the Record of Revisions
    // (document-history-spec.md §3).
    void revisionsRequested(const DocumentSpace& space);

    // Compare with published, asked for one page of the Publish revision…
    // dialog (document-history-spec.md §4.1). Carried out by the screen,
    // which owns the history actions.
    void compareWithPublishedRequested(const QString& pageId);

private:
    void updateButtons();

    // §2.3: the right-click menu, and the two ways a page is created from it.
    void showContextMenu(const QPoint& where);
    void createPage(bool asChild);

    DocumentPageRepository& m_pages;
    DocumentPageMoves&      m_moves;
    DocumentPageRemovals&   m_removals;
    DocumentRevisionStore&  m_revisions;
    DocumentPublisher&      m_publisher;

    // "Does this page have unpublished changes?" for the marker — its text
    // or its files, asked in the one place that answers it
    // (documents-layout-spec.md §1.3).
    DocumentPageStatus&     m_status;

    // What each button asks the user before it writes (§5, §6.3).
    std::unique_ptr<DocumentTreeActions> m_actions;

    QTreeWidget* m_tree            = nullptr;
    // §2.3: everything that was a button under the tree is an action on its
    // right-click menu.
    // §2.3: everything that was a button under the tree is on its
    // right-click menu, which is its own small class.
    DocumentTreeMenu* m_menu = nullptr;

    DocumentSpace             m_space;
    bool                      m_editable = false;
    QList<DocumentPage>       m_loaded;
    QHash<QString, QString>   m_titles; // page id → the title shown
};
