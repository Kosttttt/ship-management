#include "modules/documents/ui/DocumentControlWiring.h"

#include "modules/documents/ui/DocumentControlActions.h"
#include "modules/documents/ui/DocumentDetailView.h"
#include "modules/documents/ui/DocumentLibrarySelector.h"
#include "modules/documents/ui/DocumentLibraryToolbar.h"
#include "modules/documents/ui/DocumentLibraryTree.h"
#include "modules/documents/ui/DocumentRegisterActions.h"
#include "modules/documents/ui/DocumentRegisterView.h"
#include "modules/documents/ui/DocumentWidgetState.h"

namespace {

// Remembered under this name, so §3.5's "remembered" is one key and not a
// spelling in two places.
QString showArchivedKey()
{
    return QStringLiteral("showArchived");
}

} // namespace

DocumentControlWiring::DocumentControlWiring(
    DocumentSpaceRepository& documents, DocumentControlWrites& writes,
    DocumentAppliesTo& appliesTo, DocumentRegisterReader& reader,
    LookupItemRepository& lookups, VesselRepository& vessels, bool isOffice,
    DocumentLibraryToolbar* toolbar, DocumentLibrarySelector* selector,
    DocumentLibraryTree* tree, DocumentDetailView* detail, QWidget* dialogParent)
    : QObject(dialogParent)
    , m_actions(std::make_unique<DocumentControlActions>(documents, writes, appliesTo, lookups,
                                                         vessels, isOffice, dialogParent))
    , m_register(
          std::make_unique<DocumentRegisterActions>(reader, detail->registerView(), this))
    , m_toolbar(toolbar)
    , m_selector(selector)
    , m_tree(tree)
    , m_detail(detail)
{
    // Each action reports for itself that it wrote something — the one
    // `changed` below — so none of these has to be asked twice.
    connect(m_toolbar, &DocumentLibraryToolbar::propertiesRequested, this,
            [this] { m_actions->showProperties(selectedDocumentId()); });
    connect(m_toolbar, &DocumentLibraryToolbar::recordReviewRequested, this,
            [this] { m_actions->recordReview(selectedDocumentId()); });
    connect(m_toolbar, &DocumentLibraryToolbar::archiveRequested, this,
            [this] { m_actions->archive(selectedDocumentId()); });
    connect(m_toolbar, &DocumentLibraryToolbar::unarchiveRequested, this,
            [this] { m_actions->unarchive(selectedDocumentId()); });
    connect(m_toolbar, &DocumentLibraryToolbar::listsRequested, this,
            [this] { m_actions->showLists(); });

    // §4: a rename changes the name everywhere it is shown, so the whole
    // screen is re-read after anything here has written.
    connect(m_actions.get(), &DocumentControlActions::changed, this,
            &DocumentControlWiring::changed);

    connect(m_toolbar, &DocumentLibraryToolbar::registerToggled, this,
            [this](bool shown) { setRegisterShown(shown); });

    // §3.5: the tick is remembered, and both columns obey the same one.
    connect(m_toolbar, &DocumentLibraryToolbar::showArchivedToggled, this,
            [this](bool shown) {
                DocumentWidgetState::setTickedState(showArchivedKey(), shown);
                m_tree->setShowArchived(shown);
                refreshRegister();
            });

    // The register is always the library the drop-down is pointing at.
    connect(m_selector, &DocumentLibrarySelector::libraryChanged, this,
            [this] { refreshRegister(); });
    connect(m_tree, &DocumentLibraryTree::libraryChanged, this, [this] { refreshRegister(); });
    connect(m_tree, &DocumentLibraryTree::published, this, [this] { refreshRegister(); });

    // §3.7: "Double-click opens the document" — which means selecting it in
    // the tree and putting the middle column back, so one thing is selected
    // and the whole screen agrees about what.
    connect(m_detail->registerView(), &DocumentRegisterView::documentChosen, this,
            [this](const QString& documentId) {
                setRegisterShown(false);
                m_toolbar->setRegisterShown(false);
                m_tree->select(documentId, /*isFolder=*/false);
            });
    connect(m_detail->registerView(), &DocumentRegisterView::exportRequested, this,
            [this] { m_register->exportCsv(); });
}

DocumentControlWiring::~DocumentControlWiring() = default;

void DocumentControlWiring::applyRememberedShowArchived()
{
    const bool shown = DocumentWidgetState::tickedState(showArchivedKey(), false);
    m_toolbar->setShowArchived(shown);
    m_tree->setShowArchived(shown);
}

QString DocumentControlWiring::selectedDocumentId() const
{
    const DocumentLibraryNode node = m_tree->selectedNode();
    return node.isDocument() ? node.id : node.documentId;
}

void DocumentControlWiring::setRegisterShown(bool shown)
{
    m_registerShown = shown;
    if (shown) {
        refreshRegister();
        m_detail->showRegister();
    } else {
        // Putting the selection back is the screen's to do, and it is what
        // `changed()` already means: re-read what is selected.
        emit changed();
    }
}

void DocumentControlWiring::closeRegister()
{
    if (!m_registerShown) {
        return;
    }
    m_registerShown = false;
    m_toolbar->setRegisterShown(false);
}

void DocumentControlWiring::refreshRegister()
{
    if (!m_registerShown) {
        return;
    }
    m_register->refresh(m_selector->selectedVesselId(), m_selector->selectedName(),
                        m_toolbar->showsArchived());
}

// step4-followups-spec.md §6: the register, already narrowed to what is due.
//
// Shown first, then narrowed: the filter lives in the register's own filter
// row, so there has to be a register for it to be set on. The toolbar button
// is put down afterwards so the screen does not show the register with the
// button up — its own signal asks for the register again, which re-reads it
// and changes nothing else.
void DocumentControlWiring::showReviewsDue()
{
    setRegisterShown(true);
    m_toolbar->setRegisterShown(true);
    m_detail->registerView()->showReviewsDue();
}
