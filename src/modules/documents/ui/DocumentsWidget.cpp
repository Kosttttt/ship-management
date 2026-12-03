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
#include "modules/documents/ui/DocumentSearchNavigation.h"
#include "modules/documents/ui/DocumentSearchPanel.h"
#include "modules/documents/ui/DocumentSpacePanel.h"
#include "modules/documents/ui/DocumentTreePanel.h"
#include "modules/documents/ui/DocumentWidgetState.h"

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
    m_spacePanel  = new DocumentSpacePanel(spaces, removals, this);
    m_treePanel   =
        new DocumentTreePanel(pages, moves, removals, revisions, publisher, status, this);
    m_pageView    = new DocumentPageView(images, attachments, this);

    // Spaces above the tree, both on the left, the page on the right (§5).
    // Splitters rather than fixed widths, because a manual's page titles are
    // long and how much room they need is the reader's business.
    // §2.3: the space drop-down is one row at the top of the left column and
    // the tree takes all the rest, so there is no divider between them any
    // more — the column is a layout, not a splitter.
    auto* leftColumn       = new QWidget(this);
    auto* leftColumnLayout = new QVBoxLayout(leftColumn);
    leftColumnLayout->setContentsMargins(0, 0, 0, 0);
    leftColumnLayout->addWidget(m_spacePanel);
    leftColumnLayout->addWidget(m_treePanel, 1);

    // The results of a search replace the spaces and the tree while there
    // are any — a result is a way of getting to a page, and the tree is the
    // other one. The box itself now lives in the window's header, which the
    // module contributes it to (documents-layout-spec.md §2.2, §2.3).
    auto* left       = new QWidget(this);
    auto* leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->addWidget(leftColumn, 1);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setObjectName(QStringLiteral("documentsSplitter"));
    splitter->addWidget(left);
    splitter->addWidget(m_pageView);
    splitter->setStretchFactor(1, 1); // the page takes the surplus width
    splitter->setSizes({280, 820});

    // §2.3: every divider is a QSplitter and its position is remembered, so
    // a narrow tree stays narrow tomorrow.
    DocumentWidgetState::remember(splitter, QStringLiteral("main"));

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(splitter);

    connect(m_spacePanel, &DocumentSpacePanel::spaceSelected, this,
            &DocumentsWidget::spaceChanged);

    // §2.2: the search box is in the window header, and what a result means
    // is this screen's — the two are joined by DocumentSearchNavigation.
    m_searchNavigation =
        new DocumentSearchNavigation(spaces, m_spacePanel, m_treePanel, this);
    connect(m_searchNavigation, &DocumentSearchNavigation::pageChosen, this,
            &DocumentsWidget::pageChanged);

    // §2.3: the [+] beside the space drop-down makes a page, which is the
    // tree's own action.
    connect(m_spacePanel, &DocumentSpacePanel::newPageRequested, m_treePanel,
            [this] { m_treePanel->newPage(); });

    // §2.3: Publish revision… and Revisions… are in the toolbar above the
    // page now; what they do is unchanged.
    connect(m_pageView, &DocumentPageView::publishRevisionRequested, m_treePanel,
            &DocumentTreePanel::publishRevision);
    connect(m_pageView, &DocumentPageView::revisionsRequested, this,
            [this] { m_historyActions->showRevisions(m_space); });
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


void DocumentsWidget::useSearchPanel(DocumentSearchPanel* panel)
{
    m_searchNavigation->use(panel);
}
