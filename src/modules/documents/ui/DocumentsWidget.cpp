#include "modules/documents/ui/DocumentsWidget.h"

#include "modules/documents/data/DocumentAttachmentRepository.h"
#include "modules/documents/data/DocumentHistoryReader.h"
#include "modules/documents/data/DocumentSearchQuery.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/service/DocumentPublisher.h"
#include "modules/documents/service/DocumentRestorer.h"
#include "modules/documents/ui/DocumentAttachmentActions.h"
#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentHistoryActions.h"
#include "modules/documents/ui/DocumentPageActions.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentPublishDialog.h"
#include "modules/documents/ui/DocumentSearchPanel.h"
#include "modules/documents/ui/DocumentSpacePanel.h"
#include "modules/documents/ui/DocumentTreePanel.h"

#include <QMessageBox>
#include <QSplitter>
#include <QVBoxLayout>

#include <optional>

DocumentsWidget::DocumentsWidget(DocumentSpaceRepository& spaces, DocumentPageRepository& pages,
                                 DocumentPageMoves& moves, DocumentPageRemovals& removals,
                                 DocumentRevisionStore& revisions, DocumentPublisher& publisher,
                                 DocumentHistoryReader& history, DocumentRestorer& restorer,
                                 DocumentImageStore&           images,
                                 DocumentAttachmentRepository& attachments,
                                 DocumentAttachmentVersions&   attachmentVersions,
                                 DocumentAttachmentRemovals&   attachmentRemovals,
                                 DocumentAttachmentSets&       attachmentSets,
                                 DocumentAttachmentFiles& files, DocumentSearchQuery& search,
                                 DocumentPageStatus& status, QWidget* parent)
    : QWidget(parent)
    , m_spaces(spaces)
    , m_pages(pages)
    , m_revisions(revisions)
    , m_publisher(publisher)
    , m_historyActions(std::make_unique<DocumentHistoryActions>(
          pages, revisions, history, restorer, images, attachments, attachmentSets, status,
          this))
    , m_attachmentActions(std::make_unique<DocumentAttachmentActions>(
          attachments, attachmentVersions, attachmentRemovals, files, this))
    , m_pageActions(std::make_unique<DocumentPageActions>(pages, revisions, publisher, this))
    , m_attachments(attachments)
    , m_status(status)
{
    m_searchPanel = new DocumentSearchPanel(search, this);
    m_spacePanel  = new DocumentSpacePanel(spaces, removals, this);
    m_treePanel   =
        new DocumentTreePanel(pages, moves, removals, revisions, publisher, status, this);
    m_pageView    = new DocumentPageView(images, attachments, this);

    // Spaces above the tree, both on the left, the page on the right (§5).
    // Splitters rather than fixed widths, because a manual's page titles are
    // long and how much room they need is the reader's business.
    auto* leftSplitter = new QSplitter(Qt::Vertical, this);
    leftSplitter->setObjectName(QStringLiteral("documentsLeftSplitter"));
    leftSplitter->addWidget(m_spacePanel);
    leftSplitter->addWidget(m_treePanel);
    leftSplitter->setStretchFactor(1, 1); // the tree grows, the spaces list does not

    // The search box above all of it (§2.1), and its results in place of the
    // spaces and the tree while there are any — a result is a way of getting
    // to a page, and the tree is the other one.
    auto* left       = new QWidget(this);
    auto* leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->addWidget(m_searchPanel);
    leftLayout->addWidget(leftSplitter, 1);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setObjectName(QStringLiteral("documentsSplitter"));
    splitter->addWidget(left);
    splitter->addWidget(m_pageView);
    splitter->setStretchFactor(1, 1); // the page takes the surplus width
    splitter->setSizes({280, 820});

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(splitter);

    connect(m_spacePanel, &DocumentSpacePanel::spaceSelected, this,
            &DocumentsWidget::spaceChanged);
    connect(m_treePanel, &DocumentTreePanel::pageSelected, this, &DocumentsWidget::pageChanged);
    connect(m_treePanel, &DocumentTreePanel::published, this, &DocumentsWidget::refreshPage);

    connect(m_pageView, &DocumentPageView::draftSaveRequested, this,
            &DocumentsWidget::saveDraft);
    connect(m_pageView, &DocumentPageView::draftDiscardRequested, this,
            &DocumentsWidget::discardDraft);
    connect(m_pageView, &DocumentPageView::publishRequested, this,
            &DocumentsWidget::publishPage);

    // History, the Record of Revisions and the comparisons
    // (document-history-spec.md §2, §3, §4.1). Each panel says what was
    // asked for; the actions know which dialog that is.
    connect(m_pageView, &DocumentPageView::historyRequested, this,
            &DocumentsWidget::showHistory);
    connect(m_pageView, &DocumentPageView::compareWithPublishedRequested, this,
            [this] { m_historyActions->compareDraftWithPublished(m_pageId); });
    connect(m_treePanel, &DocumentTreePanel::revisionsRequested, this,
            [this](const DocumentSpace& space) { m_historyActions->showRevisions(space); });
    connect(m_treePanel, &DocumentTreePanel::compareWithPublishedRequested, this,
            [this](const QString& pageId) {
                m_historyActions->compareDraftWithPublished(pageId);
            });

    // The Attachments list's buttons (§1.1). Each action returns true when
    // something changed, so the list **and** the page are re-read in one
    // place: attaching a file changes the page's unpublished-changes bar as
    // much as editing its text does (§1.2).
    DocumentAttachmentPanel* panel = m_pageView->attachmentPanel();
    const auto               afterChange = [this, panel](bool changed) {
        if (changed) {
            panel->reload();
            refreshPage();
            m_treePanel->reload();
        }
    };

    connect(panel, &DocumentAttachmentPanel::addRequested, this,
            [this, afterChange] { afterChange(m_attachmentActions->add(m_pageId)); });
    connect(panel, &DocumentAttachmentPanel::uploadRequested, this,
            [this, afterChange](const QString& id) {
                afterChange(m_attachmentActions->uploadVersion(id));
            });
    connect(panel, &DocumentAttachmentPanel::removeRequested, this,
            [this, afterChange](const QString& id) {
                afterChange(m_attachmentActions->removeOrUndo(id));
            });
    connect(panel, &DocumentAttachmentPanel::openRequested, this,
            [this](const QString& id) { m_attachmentActions->open(id); });
    connect(panel, &DocumentAttachmentPanel::saveAsRequested, this,
            [this](const QString& id) { m_attachmentActions->saveAs(id); });
    connect(panel, &DocumentAttachmentPanel::versionsRequested, this,
            [this](const QString& id) { m_attachmentActions->showVersions(id); });

    // Search (§2.1). The trail is this screen's to work out, because it owns
    // the spaces and the tree.
    m_searchPanel->setTrailResolver([this](const DocumentSearchQuery::Hit& hit) {
        return trailForHit(hit.spaceId, hit.pageId);
    });
    connect(m_searchPanel, &DocumentSearchPanel::resultChosen, this,
            [this](const QString& spaceId, const QString& pageId, const QString&) {
                openSearchResult(spaceId, pageId);
            });

    // The vessel spaces are already there: the module makes them just before
    // it builds this widget (§4.3).
    m_spacePanel->reload();
}

DocumentsWidget::~DocumentsWidget() = default;

void DocumentsWidget::spaceChanged(const QString& spaceId)
{
    m_space = m_spacePanel->selectedSpace();

    // The space decides whether anything in it may be changed (§4.3). The
    // panels only grey their buttons; the repository is what refuses.
    const bool editable = !m_space.id.isEmpty() && m_spaces.mayEdit(m_space);
    m_treePanel->setSpace(m_space, editable);

    if (spaceId.isEmpty()) {
        m_pageView->showNothing(tr("Choose a space on the left."));
    }
}

void DocumentsWidget::pageChanged(const QString& pageId)
{
    m_pageId = pageId;
    refreshPage();
}

bool DocumentsWidget::currentState(DocumentPageState* state)
{
    std::optional<DocumentPage> page;
    if (!m_pages.findById(m_pageId, &page) || !page.has_value()) {
        return false;
    }

    // Which revision is current, the manual's number for it, and whether
    // anything about the page is unpublished — all three asked of
    // DocumentPageStatus, so that a state this screen hands to the page view
    // can never be missing the last one (documents-layout-spec.md §1.3).
    if (!m_status.stateFor(*page, m_space.isManual(), state)) {
        QMessageBox::warning(this, tr("Could not read the page"), m_status.errorString());
        return false;
    }
    return true;
}

void DocumentsWidget::refreshPage()
{
    if (m_pageId.isEmpty()) {
        m_pageView->showNothing(m_space.id.isEmpty()
                                    ? tr("Choose a space on the left.")
                                    : tr("This space has no pages yet."));
        return;
    }

    DocumentPageState state;
    if (!currentState(&state)) {
        m_pageView->showNothing(tr("This page is no longer there."));
        return;
    }

    m_pageView->showPage(state, m_space, m_treePanel->trailFor(m_pageId),
                         m_spaces.mayEdit(m_space));
}

QString DocumentsWidget::trailForHit(const QString& spaceId, const QString& pageId)
{
    // The space's name, then the page's ancestors — but only when the tree
    // on the left is already showing that space. Reading another space's
    // whole tree to label one search result would be work nobody asked for;
    // the space's name on its own is enough to say where a result is.
    std::optional<DocumentSpace> space;
    if (!m_spaces.findById(spaceId, &space) || !space.has_value()) {
        return QString();
    }
    if (spaceId == m_space.id) {
        const QStringList trail = m_treePanel->trailFor(pageId);
        if (trail.size() > 1) {
            // Without the page's own title, which the result already shows.
            return QStringList(trail.mid(0, trail.size() - 1)).join(QStringLiteral(" › "));
        }
    }
    return space->name;
}

void DocumentsWidget::openSearchResult(const QString& spaceId, const QString& pageId)
{
    if (pageId.isEmpty()) {
        return;
    }

    // Through the spaces panel, so choosing a space does everything it
    // normally does — the tree, the §4.3 editable check, all of it.
    if (spaceId != m_space.id) {
        m_spacePanel->select(spaceId);
    }

    m_pageId = pageId;
    m_treePanel->select(pageId);
    refreshPage();
}

void DocumentsWidget::showHistory()
{
    if (m_pageId.isEmpty()) {
        return;
    }

    DocumentPageState state;
    if (!currentState(&state)) {
        return;
    }

    const QStringList trail = m_treePanel->trailFor(m_pageId);
    const QString     title = trail.isEmpty() ? QString() : trail.last();

    // A restore writes the draft, so the tree's marker and the page's bar
    // are both stale (§5).
    if (m_historyActions->showHistory(state, m_space, title, m_spaces.mayEdit(m_space))) {
        m_treePanel->reload();
        refreshPage();
    }
}

void DocumentsWidget::saveDraft()
{
    if (!m_pageActions->saveDraft(m_pageId, m_pageView->draftTitle(),
                                  m_pageView->draftContent())) {
        return;
    }
    // The tree first: the title may have changed, and the marker for an
    // unpublished change has certainly appeared.
    m_treePanel->reload();
    refreshPage();
}

void DocumentsWidget::discardDraft()
{
    if (m_pageActions->discardDraft(m_pageId)) {
        m_treePanel->reload();
        refreshPage();
    }
}

void DocumentsWidget::publishPage()
{
    if (m_pageActions->publishPage(m_pageId)) {
        m_treePanel->reload();
        refreshPage();
    }
}
