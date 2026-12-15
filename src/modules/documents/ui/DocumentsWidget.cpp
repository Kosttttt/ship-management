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
#include "modules/documents/ui/DocumentFileWiring.h"
#include "modules/documents/ui/DocumentPageWiring.h"
#include "modules/documents/ui/DocumentColumnLayout.h"
#include "modules/documents/ui/DocumentReadingMode.h"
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
#include <QShortcut>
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
    DocumentCreation& creation, DocumentDraftSnapshots& snapshots, QWidget* parent)
    : QWidget(parent)
    , m_historyActions(std::make_unique<DocumentHistoryActions>(
          pages, revisions, history, restorer, images, attachments, attachmentSets, status,
          snapshots, this))
    , m_pageActions(
          std::make_unique<DocumentPageActions>(pages, revisions, publisher, lookups,
                                                snapshots, this))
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

    // §3 of documents-polish-before-import-spec.md: reading mode. The
    // controller hides the columns; the detail view hides its own
    // furniture; the header's button and F11 both reach the same toggle.
    m_reading = new DocumentReadingMode(m_libraryPanel, m_sideColumn, m_detail, this);
    connect(m_detail->pageView(), &DocumentPageView::readingModeToggleRequested,
            m_reading, &DocumentReadingMode::toggle);

    // F11 on the screen rather than on a widget: in reading mode the focus
    // is in the text, and a shortcut on the tree would be unreachable.
    // Esc only ever leaves (DocumentReadingMode::leave), so pressing it to
    // close something else cannot drop a reader into reading mode.
    auto* toggleReading = new QShortcut(QKeySequence(Qt::Key_F11), this);
    toggleReading->setContext(Qt::WidgetWithChildrenShortcut);
    connect(toggleReading, &QShortcut::activated, m_reading, &DocumentReadingMode::toggle);

    auto* leaveReading = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    leaveReading->setContext(Qt::WidgetWithChildrenShortcut);
    connect(leaveReading, &QShortcut::activated, m_reading, &DocumentReadingMode::leave);

    // §3: "Ctrl+PageDown and Ctrl+PageUp move to the next and previous
    // section". Not only in reading mode — a reader working through a
    // manual wants them either way, and a key that works in one mode and
    // not the other is a key nobody trusts.
    auto* nextSection = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_PageDown), this);
    nextSection->setContext(Qt::WidgetWithChildrenShortcut);
    connect(nextSection, &QShortcut::activated, this,
            [this] { m_tree->selectAdjacentPage(/*forwards=*/true); });

    auto* previousSection = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_PageUp), this);
    previousSection->setContext(Qt::WidgetWithChildrenShortcut);
    connect(previousSection, &QShortcut::activated, this,
            [this] { m_tree->selectAdjacentPage(/*forwards=*/false); });

    // Last, after the widgets are laid out: restoring it from the
    // constructor would hide columns a splitter has not sized yet.
    m_reading->restoreRemembered();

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

    // The page's own buttons and autosave's write, in a class of their
    // own (documents-editor-fixes-spec.md §4), as for the other two
    // views below.
    auto* pageWiring =
        new DocumentPageWiring(m_detail->pageView(), m_pageActions.get(),
                               m_historyActions.get(), m_presenter.get(), m_tree,
                               spaces, this);
    connect(pageWiring, &DocumentPageWiring::changed, this,
            &DocumentsWidget::reloadAfterChange);

    // A File document's own buttons, in a class of their own
    // (documents-editor-fixes-spec.md §4), the same way the Attachments
    // column's are below.
    auto* fileWiring = new DocumentFileWiring(m_detail->fileView(),
                                              m_fileActions.get(), m_presenter.get(), this);
    connect(fileWiring, &DocumentFileWiring::changed, this,
            &DocumentsWidget::reloadAfterChange);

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
