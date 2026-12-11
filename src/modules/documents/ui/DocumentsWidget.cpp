#include "modules/documents/ui/DocumentsWidget.h"

#include "modules/documents/data/DocumentAttachmentRepository.h"
#include "modules/documents/data/DocumentHistoryReader.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/data/DocumentSearchQuery.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/service/DocumentFilePublisher.h"
#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/service/DocumentPublisher.h"
#include "modules/documents/service/DocumentRestorer.h"
#include "modules/documents/ui/DocumentAttachmentActions.h"
#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentPageOutline.h"
#include "modules/documents/ui/DocumentSideColumn.h"
#include "modules/documents/ui/DocumentAttachmentWiring.h"
#include "modules/documents/ui/DocumentColumnLayout.h"
#include "modules/documents/ui/DocumentControlWiring.h"
#include "modules/documents/ui/DocumentDetailPresenter.h"
#include "modules/documents/ui/DocumentDetailView.h"
#include "modules/documents/ui/DocumentFileActions.h"
#include "modules/documents/ui/DocumentFileView.h"
#include "modules/documents/ui/DocumentHistoryActions.h"
#include "modules/documents/ui/DocumentLibraryPanel.h"
#include "modules/documents/ui/DocumentLibraryToolbar.h"
#include "modules/documents/ui/DocumentLibrarySelector.h"
#include "modules/documents/ui/DocumentLibraryTree.h"
#include "modules/documents/ui/DocumentLibraryTreeActions.h"
#include "modules/documents/ui/DocumentOverviewView.h"
#include "modules/documents/ui/DocumentPageActions.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentSearchNavigation.h"
#include "modules/documents/ui/DocumentSearchPanel.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QMessageBox>
#include <QSplitter>
#include <QVBoxLayout>

#include <optional>


DocumentsWidget::DocumentsWidget(
    DocumentLibraryScope& scope, DocumentFolderRepository& folders,
    DocumentFolderMoves& folderMoves, DocumentFolderRemovals& folderRemovals,
    DocumentStandardFolderApplier& standardFolders, DocumentStandardFolders& standardStructure,
    DocumentSpaceRepository& spaces, DocumentSpaceWrites& spaceWrites,
    DocumentPageRepository& pages, DocumentPageMoves& moves, DocumentPageRemovals& removals,
    DocumentRevisionStore& revisions, DocumentPublisher& publisher,
    DocumentHistoryReader& history, DocumentRestorer& restorer, DocumentImageStore& images,
    DocumentAttachmentRepository& attachments, DocumentAttachmentVersions& attachmentVersions,
    DocumentAttachmentRemovals& attachmentRemovals, DocumentAttachmentSets& attachmentSets,
    DocumentAttachmentFiles& files, DocumentFileVersions& fileVersions,
    DocumentFilePublisher& filePublisher, DocumentSearchQuery& search,
    DocumentPageStatus& status, LookupItemRepository& lookups,
    DocumentControlWrites& controlWrites, DocumentAppliesTo& appliesTo,
    DocumentRegisterReader& registerReader, VesselRepository& vessels,
    DocumentCreation& creation, QWidget* parent)
    : QWidget(parent)
    , m_spaces(spaces)
    , m_historyActions(std::make_unique<DocumentHistoryActions>(
          pages, revisions, history, restorer, images, attachments, attachmentSets, status,
          this))
    , m_pageActions(
          std::make_unique<DocumentPageActions>(pages, revisions, publisher, lookups, this))
    , m_attachmentActions(std::make_unique<DocumentAttachmentActions>(
          attachments, attachmentVersions, attachmentRemovals, files, this))
    , m_fileActions(std::make_unique<DocumentFileActions>(filePublisher, fileVersions, files,
                                                         revisions, lookups, this))
{
    m_selector = new DocumentLibrarySelector(scope, this);
    m_tree     = new DocumentLibraryTree(folders, folderMoves, folderRemovals, spaces,
                                         spaceWrites, standardFolders, standardStructure, pages,
                                         moves, removals, revisions, publisher, status,
                                         filePublisher, lookups, creation, this);
    m_libraryPanel    = new DocumentLibraryPanel(m_selector, m_tree, this);
    m_detail          = new DocumentDetailView(images, this);
    m_attachmentPanel = new DocumentAttachmentPanel(attachments, this);
    m_outline         = new DocumentPageOutline(this);
    m_sideColumn      = new DocumentSideColumn(m_outline, m_attachmentPanel, this);

    // §5: three columns, both side ones foldable, and every divider's
    // position remembered (documents-layout-spec.md §2.3).
    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setObjectName(QStringLiteral("documentsSplitter"));
    splitter->addWidget(m_libraryPanel);
    splitter->addWidget(m_detail);
    splitter->addWidget(m_sideColumn);
    splitter->setStretchFactor(1, 1); // the middle takes the surplus width
    splitter->setSizes(DocumentColumnLayout::defaultWidths());
    DocumentWidgetState::remember(splitter, QStringLiteral("main"));

    // §6: where the columns are, and how a folded one comes back, all in one
    // place beside this screen.
    m_columns = new DocumentColumnLayout(splitter, m_libraryPanel, m_sideColumn);

    // §7: the outline follows the page on screen. The page view says when
    // that changes, because it is the one place that knows which of its two
    // views the page landed in.
    connect(m_detail, &DocumentDetailView::outlineSourceChanged, m_outline,
            &DocumentPageOutline::follow);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(splitter);

    m_presenter = std::make_unique<DocumentDetailPresenter>(
        spaces, pages, status, filePublisher, revisions, lookups, registerReader, m_tree,
        m_detail, m_attachmentPanel, this);

    // **§3.2: one word for one thing.** The three action classes that ask and
    // report in the document's own words — "Delete section?", "Throw away the
    // unpublished changes to this section?", "Remove 'Form 4' from this
    // section?" — have no document to hand at the moment they speak. They are
    // told here, from the single place that knows a different document is on
    // screen, so no screen has to remember to pass it and none of them can
    // disagree with the menu that opened it.
    m_presenter->setOnDocumentChanged([this](SpaceKind kind) {
        m_pageActions->setDocumentKind(kind);
        m_historyActions->setDocumentKind(kind);
        m_attachmentActions->setDocumentKind(kind);
    });

    connectTree();
    connectPageView();
    connectFileView();

    // The Attachments column's own buttons, in a class of their own
    // (CLAUDE.md §9).
    auto* attachmentWiring = new DocumentAttachmentWiring(
        m_attachmentPanel, m_attachmentActions.get(), m_presenter.get(), this);
    connect(attachmentWiring, &DocumentAttachmentWiring::changed, this,
            &DocumentsWidget::reloadAfterChange);

    connect(m_libraryPanel, &DocumentLibraryPanel::resetLayoutRequested, m_columns,
            &DocumentColumnLayout::reset);

    // document-control-register-spec.md §3.1, §3.5, §3.6, §3.7 and §4, in
    // one class of their own. "Is this installation the office" is asked as
    // "may it edit the standard structure", which §4 of the library spec
    // makes the same question — so there is one answer to it.
    m_control = std::make_unique<DocumentControlWiring>(
        spaces, controlWrites, appliesTo, registerReader, lookups, vessels,
        scope.mayEditStandardStructure(), m_libraryPanel->toolbar(), m_selector, m_tree,
        m_detail, this);
    connect(m_control.get(), &DocumentControlWiring::changed, this,
            &DocumentsWidget::reloadAfterChange);

    // §2.2: the search box is in the window header, and what a result means
    // is this screen's — the two are joined by DocumentSearchNavigation.
    m_searchNavigation = new DocumentSearchNavigation(spaces, m_selector, m_tree, this);

    // §3.5: whichever way the reader left "Show archived", before the tree
    // reads anything.
    m_control->applyRememberedShowArchived();

    // The drop-down chose a library in its own constructor, before anything
    // was connected to it, so the tree is pointed at that library here.
    m_tree->setLibrary(m_selector->selectedVesselId());
}

DocumentsWidget::~DocumentsWidget() = default;

void DocumentsWidget::connectTree()
{
    connect(m_selector, &DocumentLibrarySelector::libraryChanged, this,
            [this](const QString& vesselId) {
                // §2: "immediately on ... switching library". Before the tree
                // is pointed anywhere else, while the page being written is
                // still the one selected.
                m_detail->pageView()->flushPendingSave();
                m_tree->setLibrary(vesselId);
            });

    // §3.7: the register replaced the middle column, and choosing something
    // in the tree is a request to see that something — so the button comes
    // back up by itself.
    connect(m_tree, &DocumentLibraryTree::nodeSelected, this,
            [this](const DocumentLibraryNode& node) {
                m_control->closeRegister();
                m_presenter->selected(node);
            });
    connect(m_tree, &DocumentLibraryTree::published, this, [this] { m_presenter->refresh(); });

    // A folder or a document was created, renamed, moved or deleted, so the
    // breadcrumb and the heading in the middle are stale.
    connect(m_tree, &DocumentLibraryTree::libraryChanged, this, [this] { m_presenter->refresh(); });

    // step4-followups-spec.md §5: a brand-new section is already selected by
    // the time this arrives, so all that is left is to open the editor on it.
    // The presenter is refreshed first, so the editor opens on the page the
    // middle column is showing rather than on whatever it held before.
    connect(m_tree, &DocumentLibraryTree::openForEditing, this, [this](const QString&) {
        m_presenter->refresh();
        m_detail->pageView()->startEditingWithTitleSelected();
    });

    connect(m_tree, &DocumentLibraryTree::compareWithPublishedRequested, this,
            [this](const QString& pageId) {
                m_historyActions->compareDraftWithPublished(pageId);
            });

    // §5: the middle column's own buttons — "New folder here", "New document
    // here ▾", "New section" — reach the same implementations §3's toolbar
    // reaches, through the tree.
    DocumentOverviewView* overview = m_detail->overview();
    connect(overview, &DocumentOverviewView::newFolderRequested, m_tree->actions(),
            &DocumentLibraryTreeActions::newFolder);
    connect(overview, &DocumentOverviewView::newDocumentRequested, m_tree->actions(),
            &DocumentLibraryTreeActions::newDocument);
    connect(overview, &DocumentOverviewView::newChildRequested, m_tree->actions(),
            &DocumentLibraryTreeActions::newChild);
    connect(overview, &DocumentOverviewView::publishRevisionRequested, m_tree->actions(),
            &DocumentLibraryTreeActions::publishRevision);
    connect(overview, &DocumentOverviewView::revisionsRequested, this,
            [this] { m_historyActions->showRevisions(m_presenter->document()); });

    // §5: "its table of contents (sections or pages, clickable)" — which
    // means selecting it in the tree, so that one thing is selected and the
    // whole screen agrees about what.
    connect(overview, &DocumentOverviewView::entryActivated, this,
            [this](const QString& id, bool isFolder) { m_tree->select(id, isFolder); });
}

void DocumentsWidget::connectPageView()
{
    DocumentPageView* page = m_detail->pageView();

    // documents-editor-redesign-spec.md §2 and §9.2: the save carries the
    // page it belongs to. Taking the id from the presenter here is exactly
    // the bug the developer found — by the time a click on another section
    // reaches this screen, the presenter has already selected that other
    // section, so the first section's words would be written over the second
    // one's.
    connect(page, &DocumentPageView::draftSaveRequested, this,
            &DocumentsWidget::saveDraftFor);

    // §2: a page whose save keeps failing, where the reader chose to stay
    // with the work rather than lose it.
    connect(page, &DocumentPageView::returnToPageRequested, this,
            [this](const QString& pageId) { m_tree->select(pageId, /*isFolder=*/false); });

    connect(page, &DocumentPageView::draftDiscardRequested, this,
            &DocumentsWidget::discardDraft);
    connect(page, &DocumentPageView::publishRequested, this, &DocumentsWidget::publishPage);

    // §2.3: Publish revision… and Revisions… are in the toolbar above the
    // page. Publishing a manual covers every page of it, so it stays the
    // tree's to carry out.
    connect(page, &DocumentPageView::publishRevisionRequested, m_tree->actions(),
            &DocumentLibraryTreeActions::publishRevision);
    connect(page, &DocumentPageView::revisionsRequested, this,
            [this] { m_historyActions->showRevisions(m_presenter->document()); });

    connect(page, &DocumentPageView::historyRequested, this, &DocumentsWidget::showHistory);
    connect(page, &DocumentPageView::compareWithPublishedRequested, this,
            [this] { m_historyActions->compareDraftWithPublished(m_presenter->pageId()); });
}

void DocumentsWidget::connectFileView()
{
    DocumentFileView* file = m_detail->fileView();

    // Open and Save as… act on the version the view is showing, so that
    // nobody opens a published file while reading about an uploaded one.
    connect(file, &DocumentFileView::openRequested, this,
            [this, file] { m_fileActions->open(file->shownVersionId()); });
    connect(file, &DocumentFileView::saveAsRequested, this,
            [this, file] { m_fileActions->saveAs(file->shownVersionId()); });

    // Both change what is current, so the tree's marker and the view are
    // re-read together.
    connect(file, &DocumentFileView::uploadRequested, this, [this] {
        if (m_fileActions->upload(m_presenter->document().id)) {
            reloadAfterChange();
        }
    });
    connect(file, &DocumentFileView::publishRequested, this, [this] {
        if (m_fileActions->publish(m_presenter->document().id,
                                   m_presenter->document().name)) {
            reloadAfterChange();
        }
    });

    connect(file, &DocumentFileView::historyRequested, this,
            [this] { m_fileActions->showHistory(m_presenter->document().id, m_presenter->document().name); });
}

void DocumentsWidget::reloadAfterChange()
{
    // The tree first: a title may have changed, and the marker for an
    // unpublished change has certainly appeared. Its reload announces the
    // selection again, which is what redraws the other two columns.
    m_tree->reload();
    m_presenter->refresh();

    // §3.7: unless the register is what is being looked at, in which case
    // the write it has just shown belongs in it.
    if (m_control->registerShown()) {
        m_control->refreshRegister();
        m_detail->showRegister();
    }
}

// §2: autosave's write. Quiet, because a failure is shown in the page's own
// status line and retried — a message box every ten seconds would be worse
// than the failure. The page view is told the outcome either way, which is
// what turns the status line red and what makes leaving the page ask first.
void DocumentsWidget::saveDraftFor(const QString& pageId, const QString& title,
                                   const QString& content)
{
    DocumentPageView* page = m_detail->pageView();

    QString error;
    if (!m_pageActions->saveDraftQuietly(pageId, title, content, &error)) {
        page->noteSaveFailed(error);
        return;
    }
    page->noteSaveSucceeded();

    // The tree's "unpublished changes" dot and the page's own Publish button
    // are both stale now. The page view keeps the cursor where it is, because
    // the page it is showing has not changed.
    reloadAfterChange();
}

void DocumentsWidget::discardDraft()
{
    if (m_pageActions->discardDraft(m_presenter->pageId())) {
        reloadAfterChange();
    }
}

void DocumentsWidget::publishPage()
{
    if (m_pageActions->publishPage(m_presenter->pageId())) {
        reloadAfterChange();
    }
}

void DocumentsWidget::showHistory()
{
    DocumentPageState state;
    if (m_presenter->pageId().isEmpty() || !m_presenter->currentState(&state)) {
        return;
    }

    const QStringList trail = m_tree->trail();
    const QString     title = trail.isEmpty() ? QString() : trail.last();

    // A restore writes the draft, so the tree's marker and the page's bar
    // are both stale (document-management-spec.md §5).
    const DocumentSpace document = m_presenter->document();
    if (m_historyActions->showHistory(state, document, title, m_spaces.mayEdit(document))) {
        reloadAfterChange();
    }
}

void DocumentsWidget::useSearchPanel(DocumentSearchPanel* panel)
{
    m_searchNavigation->use(panel);
}

// step4-followups-spec.md §6: "a View button that opens Documents → Register
// filtered to 'Review due'." The library is chosen first, because the
// register is always the library the drop-down points at — which is also why
// an empty id needs no special case: it is this module's word for Company.
void DocumentsWidget::showReviewsDue(const QString& vesselId)
{
    m_selector->select(vesselId);
    m_control->showReviewsDue();
}
