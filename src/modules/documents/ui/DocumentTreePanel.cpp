#include "modules/documents/ui/DocumentTreePanel.h"

#include "modules/documents/data/DocumentPageMoves.h"
#include "modules/documents/data/DocumentPageRemovals.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/service/DocumentPublisher.h"
#include "modules/documents/ui/DocumentTreeActions.h"
#include "modules/documents/ui/DocumentTreeMenu.h"
#include "modules/documents/ui/DocumentTreeRow.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QAction>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <memory>
#include <optional>

namespace {

constexpr int kPageIdRole = Qt::UserRole + 1;

} // namespace

DocumentTreePanel::DocumentTreePanel(DocumentPageRepository& pages, DocumentPageMoves& moves,
                                     DocumentPageRemovals&  removals,
                                     DocumentRevisionStore& revisions,
                                     DocumentPublisher& publisher, DocumentPageStatus& status,
                                     QWidget* parent)
    : QWidget(parent)
    , m_pages(pages)
    , m_moves(moves)
    , m_removals(removals)
    , m_revisions(revisions)
    , m_publisher(publisher)
    , m_status(status)
    , m_actions(std::make_unique<DocumentTreeActions>(
          pages, moves, removals, revisions, publisher, this,
          // The Publish revision… dialog's per-page Compare. Passed straight
          // out as a signal, because reading a page to compare it is the
          // screen's job and not the tree's (§4.1).
          [this](const QString& pageId) { emit compareWithPublishedRequested(pageId); }))
{
    m_tree = new QTreeWidget(this);
    m_tree->setObjectName(QStringLiteral("documentPageTree"));
    m_tree->setHeaderHidden(true);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    // documents-layout-spec.md §2.3: the tree uses the whole height of the
    // left column, and everything that was a button under it is on the
    // right-click menu. Seven buttons stacked under a tree took the height a
    // manual's chapters needed, to offer things that are only ever done to
    // the page already under the pointer.
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);

    m_menu = new DocumentTreeMenu(this);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_tree, 1);

    connect(m_tree, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem*, QTreeWidgetItem*) {
                updateButtons();
                emit pageSelected(selectedPageId());
            });
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this,
            &DocumentTreePanel::showContextMenu);

    // Each action asks the user something, which DocumentTreeActions owns,
    // and returns true when something changed — so the reload is here, in one
    // place, rather than in each action.
    //
    // A new page beside the one clicked, or under it: the two the spec asks
    // for, and the difference between a chapter and a section of one.
    connect(m_menu, &DocumentTreeMenu::newPageHere, this,
            [this] { createPage(/*asChild=*/false); });
    connect(m_menu, &DocumentTreeMenu::newChildPage, this,
            [this] { createPage(/*asChild=*/true); });

    connect(m_menu, &DocumentTreeMenu::deleteRequested, this, [this] {
        const QString pageId = selectedPageId();
        if (m_actions->deleteOrWithdraw(m_space, pageId, m_titles.value(pageId))) {
            reload();
        }
    });
    connect(m_menu, &DocumentTreeMenu::undoWithdrawRequested, this, [this] {
        if (m_actions->undoWithdraw(selectedPageId())) {
            reload();
        }
    });
    connect(m_menu, &DocumentTreeMenu::moveToRequested, this, [this] {
        if (m_actions->moveTo(selectedPageId(), m_loaded, m_titles)) {
            reload();
        }
    });
    connect(m_menu, &DocumentTreeMenu::moveUpRequested, this, [this] {
        if (m_moves.moveUp(selectedPageId())) {
            reload();
        } else {
            QMessageBox::warning(this, tr("Could not move the page"), m_moves.errorString());
        }
    });
    connect(m_menu, &DocumentTreeMenu::moveDownRequested, this, [this] {
        if (m_moves.moveDown(selectedPageId())) {
            reload();
        } else {
            QMessageBox::warning(this, tr("Could not move the page"), m_moves.errorString());
        }
    });
}

void DocumentTreePanel::createPage(bool asChild)
{
    // A page beside the selected one shares its parent; a child page goes
    // under it. With nothing selected, both make a page at the top.
    const QString selected = selectedPageId();
    QString       parentId;
    if (asChild) {
        parentId = selected;
    } else {
        for (const DocumentPage& page : m_loaded) {
            if (page.id == selected) {
                parentId = page.parentId;
                break;
            }
        }
    }

    if (m_actions->createPage(m_space, parentId)) {
        reload();
    }
}

// Out of line because m_actions holds a type the header only names.
DocumentTreePanel::~DocumentTreePanel() = default;

void DocumentTreePanel::newPage()
{
    createPage(/*asChild=*/false);
}

void DocumentTreePanel::publishRevision()
{
    // §2.3 moved Publish revision… to the toolbar above the page, but what
    // it does is still the tree's: it covers every page of the space.
    if (m_actions->publishManual(m_space)) {
        reload();
        emit published();
    }
}

void DocumentTreePanel::showContextMenu(const QPoint& where)
{
    // Right-clicking a page selects it first, so every action acts on what
    // was clicked rather than on whatever was selected before.
    QTreeWidgetItem* item = m_tree->itemAt(where);
    if (item != nullptr) {
        m_tree->setCurrentItem(item);
    }
    updateButtons();

    m_menu->popupAt(this, m_tree->viewport()->mapToGlobal(where), item != nullptr);
}

void DocumentTreePanel::setSpace(const DocumentSpace& space, bool editable)
{
    m_space    = space;
    m_editable = editable;
    reload();
}

void DocumentTreePanel::reload()
{
    const QString previous = selectedPageId();

    m_loaded.clear();
    m_titles.clear();

    if (!m_space.id.isEmpty() && !m_pages.listTree(m_space.id, &m_loaded)) {
        QMessageBox::warning(this, tr("Could not read the pages"), m_pages.errorString());
    }

    const QSignalBlocker blocker(m_tree);
    m_tree->clear();

    // The list arrives with every parent before its own children, so one
    // pass fills the tree and nothing has to be looked up twice.
    QHash<QString, QTreeWidgetItem*> items;
    QTreeWidgetItem*                 restore = nullptr;

    for (const DocumentPage& page : m_loaded) {
        const QString title = DocumentTreeRow::titleOf(
            page, const_cast<DocumentRevisionStore&>(m_revisions));
        m_titles.insert(page.id, title);

        QTreeWidgetItem* parent = items.value(page.parentId, nullptr);
        auto* item = parent == nullptr ? new QTreeWidgetItem(m_tree) : new QTreeWidgetItem(parent);

        item->setData(0, kPageIdRole, page.id);

        // Its text **or** its files: a page whose only change is an attached
        // form carried no marker at all while this asked hasDraft()
        // (documents-layout-spec.md §1.3).
        bool changed = false;
        if (!m_status.hasUnpublishedChanges(page, &changed)) {
            QMessageBox::warning(this, tr("Could not read the page"), m_status.errorString());
        }
        DocumentTreeRow::decorate(item, page, title, changed);

        items.insert(page.id, item);
        if (page.id == previous) {
            restore = item;
        }
    }

    m_tree->expandAll();
    if (restore != nullptr) {
        m_tree->setCurrentItem(restore);
    } else if (m_tree->topLevelItemCount() > 0) {
        m_tree->setCurrentItem(m_tree->topLevelItem(0));
    }

    updateButtons();
    emit pageSelected(selectedPageId());
}

void DocumentTreePanel::select(const QString& pageId)
{
    const QList<QTreeWidgetItem*> found =
        m_tree->findItems(QString(), Qt::MatchContains | Qt::MatchRecursive);
    for (QTreeWidgetItem* item : found) {
        if (item->data(0, kPageIdRole).toString() == pageId) {
            m_tree->setCurrentItem(item);
            m_tree->scrollToItem(item);
            return;
        }
    }
}

QString DocumentTreePanel::selectedPageId() const
{
    const QTreeWidgetItem* item = m_tree->currentItem();
    return item == nullptr ? QString() : item->data(0, kPageIdRole).toString();
}

QStringList DocumentTreePanel::trailFor(const QString& pageId) const
{
    QStringList trail;
    QString     current = pageId;

    // Up through the parents, then reversed: the breadcrumb reads from the
    // space down to the page (§5).
    for (int guard = 0; guard < 1000 && !current.isEmpty(); ++guard) {
        const DocumentPage* found = nullptr;
        for (const DocumentPage& page : m_loaded) {
            if (page.id == current) {
                found = &page;
                break;
            }
        }
        if (found == nullptr) {
            break;
        }
        trail.prepend(m_titles.value(found->id, found->draftTitle));
        current = found->parentId;
    }

    if (!m_space.name.isEmpty()) {
        trail.prepend(m_space.name);
    }
    return trail;
}

void DocumentTreePanel::updateButtons()
{
    const bool hasSpace = !m_space.id.isEmpty();
    const bool hasPage  = !selectedPageId().isEmpty();

    // Undo withdraw only exists while something is waiting to be withdrawn.
    bool withdrawing = false;
    for (const DocumentPage& page : m_loaded) {
        if (page.id == selectedPageId()) {
            withdrawing = page.withdrawPending;
        }
    }

    m_menu->update(hasSpace, hasPage, m_editable, withdrawing);

    // Publish revision… and Revisions… are in the toolbar above the page
    // now (§2.3), so the tree no longer decides whether to show them — the
    // page view does, from the same space.
}

