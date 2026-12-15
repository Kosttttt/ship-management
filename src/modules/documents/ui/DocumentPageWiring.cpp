#include "modules/documents/ui/DocumentPageWiring.h"

#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/ui/DocumentDetailPresenter.h"
#include "modules/documents/ui/DocumentHistoryActions.h"
#include "modules/documents/ui/DocumentLibraryTree.h"
#include "modules/documents/ui/DocumentLibraryTreeActions.h"
#include "modules/documents/ui/DocumentPageActions.h"
#include "modules/documents/ui/DocumentPageView.h"

DocumentPageWiring::DocumentPageWiring(DocumentPageView*        view,
                                       DocumentPageActions*     pageActions,
                                       DocumentHistoryActions*  historyActions,
                                       DocumentDetailPresenter* presenter,
                                       DocumentLibraryTree* tree, DocumentSpaceRepository& spaces,
                                       QObject* parent)
    : QObject(parent)
    , m_view(view)
    , m_pageActions(pageActions)
    , m_history(historyActions)
    , m_presenter(presenter)
    , m_tree(tree)
    , m_spaces(spaces)
{
    // §9.2: the save carries the page it belongs to — see the header.
    connect(view, &DocumentPageView::draftSaveRequested, this,
            &DocumentPageWiring::saveDraftFor);

    // §1 of documents-polish-before-import-spec.md: the editing session a
    // snapshot's "before editing" copy belongs to. The view is the one
    // place that knows a different page is on screen.
    connect(view, &DocumentPageView::editingSessionChanged, this,
            [this](const QString& left, const QString& opened) {
                if (!left.isEmpty()) {
                    m_pageActions->endEditingSession(left);
                }
                if (!opened.isEmpty()) {
                    m_pageActions->startEditingSession(opened);
                }
            });

    // §2: a page whose save keeps failing, where the reader chose to stay
    // with the work rather than lose it.
    connect(view, &DocumentPageView::returnToPageRequested, this,
            [this](const QString& pageId) { m_tree->select(pageId, /*isFolder=*/false); });

    connect(view, &DocumentPageView::draftDiscardRequested, this, [this] {
        if (m_pageActions->discardDraft(m_presenter->pageId())) {
            emit changed();
        }
    });
    connect(view, &DocumentPageView::publishRequested, this, [this] {
        if (m_pageActions->publishPage(m_presenter->pageId())) {
            emit changed();
        }
    });

    // §2.3: Publish revision… and Revisions… are in the toolbar above the
    // page. Publishing a manual covers every page of it, so it stays the
    // tree's to carry out.
    connect(view, &DocumentPageView::publishRevisionRequested, tree->actions(),
            &DocumentLibraryTreeActions::publishRevision);
    connect(view, &DocumentPageView::revisionsRequested, this,
            [this] { m_history->showRevisions(m_presenter->document()); });

    connect(view, &DocumentPageView::historyRequested, this, &DocumentPageWiring::showHistory);
    connect(view, &DocumentPageView::compareWithPublishedRequested, this,
            [this] { m_history->compareDraftWithPublished(m_presenter->pageId()); });
}

// §2: autosave's write. Quiet, because a failure is shown in the page's own
// status line and retried — a message box every ten seconds would be worse
// than the failure. The page view is told the outcome either way, which is
// what turns the status line red and what makes leaving the page ask first.
void DocumentPageWiring::saveDraftFor(const QString& pageId, const QString& title,
                                     const QString& content)
{
    QString error;
    if (!m_pageActions->saveDraftQuietly(pageId, title, content, &error)) {
        m_view->noteSaveFailed(error);
        return;
    }
    m_view->noteSaveSucceeded();

    // The tree's "unpublished changes" dot and the page's own Publish button
    // are both stale now. The page view keeps the cursor where it is, because
    // the page it is showing has not changed.
    emit changed();
}

void DocumentPageWiring::showHistory()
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
    if (m_history->showHistory(state, document, title, m_spaces.mayEdit(document))) {
        emit changed();
    }
}
