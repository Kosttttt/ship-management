#include "modules/documents/ui/DocumentPageView.h"

#include "modules/documents/domain/DocumentWords.h"

#include "modules/documents/ui/DocumentPageEditor.h"
#include "modules/documents/ui/DocumentPageStack.h"
#include "modules/documents/ui/DocumentReferenceCopier.h"
#include "modules/documents/ui/DocumentRichEdit.h"
#include "modules/documents/ui/DocumentTrailLabel.h"
#include "modules/documents/ui/DocumentPageHeader.h"
#include "modules/documents/ui/DocumentPageSaveGuard.h"
#include "modules/documents/ui/DocumentPageToolbar.h"

#include <QFont>
#include <QLabel>
#include <QHideEvent>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {

} // namespace

DocumentPageView::DocumentPageView(DocumentImageStore& images, QWidget* parent)
    : QWidget(parent)
    , m_images(images)
{
    m_breadcrumb =
        new DocumentTrailLabel(QStringLiteral("documentBreadcrumb"), /*bold=*/true, this);

    m_header  = new DocumentPageHeader(this);
    m_toolbar = new DocumentPageToolbar(this);

    // The two views and the swap between them, in a class of their own
    // (documents-editor-fixes-spec.md §4): nothing here needs to know that
    // there are two widgets or in what order they sit.
    m_views = new DocumentPageStack(m_images, this);

    m_saving = new DocumentPageSaveGuard(m_header, m_toolbar, m_views->editorPage(), this);

    // §2: Copy reference in both of the stack's widgets — the editor and
    // the reading view, which is also what Preview shows. The heading
    // number comes from whichever one was right-clicked, because only it
    // knows where its cursor is.
    m_references = new DocumentReferenceCopier(this, this);
    for (DocumentRichEdit* text : {m_views->editorPage()->editor(), m_views->reader()}) {
        connect(text, &DocumentRichEdit::contextMenuBuilding, this, [this, text](QMenu* menu) {
            m_references->addItemTo(menu, text->headingNumberAtCursor());
        });
    }
    connect(m_references, &DocumentReferenceCopier::copied, this,
            &DocumentPageView::referenceCopied);

    // §3: the header's button asks the screen, which owns the panels too —
    // this view can only hide its own furniture.
    connect(m_header, &DocumentPageHeader::readingModeToggled, this,
            &DocumentPageView::readingModeToggleRequested);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_breadcrumb);
    layout->addWidget(m_header);
    layout->addWidget(m_toolbar);
    layout->addWidget(m_views, 1);

    connect(m_saving, &DocumentPageSaveGuard::saveNow, this,
            &DocumentPageView::requestDraftSave);
    connect(m_saving, &DocumentPageSaveGuard::publishRequested, this,
            &DocumentPageView::publishRequested);
    connect(m_saving, &DocumentPageSaveGuard::publishRevisionRequested, this,
            &DocumentPageView::publishRevisionRequested);

    connect(m_toolbar, &DocumentPageToolbar::previewRequested, this,
            &DocumentPageView::showPreview);
    connect(m_toolbar, &DocumentPageToolbar::backToEditingRequested, this,
            &DocumentPageView::backToEditing);
    connect(m_toolbar, &DocumentPageToolbar::discardDraftRequested, this,
            &DocumentPageView::confirmDiscardDraft);

    connect(m_toolbar, &DocumentPageToolbar::revisionsRequested, this,
            &DocumentPageView::revisionsRequested);
    connect(m_toolbar, &DocumentPageToolbar::historyRequested, this,
            &DocumentPageView::historyRequested);
    connect(m_toolbar, &DocumentPageToolbar::compareWithPublishedRequested, this,
            &DocumentPageView::compareWithPublishedRequested);

    showNothing(tr("Choose a document on the left."));
}

DocumentPageView::~DocumentPageView()
{
    // §2: "immediately on ... closing the window". The destructor is the last
    // moment anything can be written, and a signal emitted from here still
    // reaches a screen that is being torn down after this widget.
    if (m_saving->isPending()) {
        requestDraftSave();
    }
}

void DocumentPageView::requestDraftSave()
{
    if (m_editingPageId.isEmpty()) {
        return;
    }
    emit draftSaveRequested(m_editingPageId, m_header->title(), m_views->content());
}

bool DocumentPageView::leaveCurrentPage()
{
    if (!m_saving->isPending()) {
        return true;
    }

    // The ordinary case: write it and go. The page id travels with the text,
    // so it lands on the section it was typed in (§9.2).
    m_saving->flush();

    // flush() is synchronous: the screen writes and reports back inside it,
    // so by here the state is either Saved or Failed.
    if (!m_saving->hasFailed()) {
        return true;
    }

    if (m_saving->askAfterFailedSave() == DocumentPageSaveGuard::AfterFailure::KeepEditing) {
        // The screen has already selected something else, so the way back to
        // the work is to ask it to select this page again.
        emit returnToPageRequested(m_editingPageId);
        return false;
    }

    return true;
}

void DocumentPageView::showNothing(const QString& message)
{
    if (!leaveCurrentPage()) {
        return;
    }

    m_state         = DocumentPageState();
    m_space         = DocumentSpace();
    m_editable      = false;

    const QString left = m_editingPageId;
    m_editingPageId.clear();
    if (!left.isEmpty()) {
        emit editingSessionChanged(left, QString());
    }
    m_saving->forget();

    m_breadcrumb->setText(message);
    m_header->showNothing(QString());
    m_toolbar->showNothing();
    m_views->clear();

    emit outlineSourceChanged(nullptr, QString(), SpaceKind::Unset);
}

void DocumentPageView::showPage(const DocumentPageState& state, const DocumentSpace& space,
                                const QString& revisionLine, const QStringList& trail,
                                bool editable, const QString& numberPrefix,
                                const QString& publishLabel)
{
    // The same page again — a reload after a save or a publish. Leaving it
    // would mean writing what was just written, and would reset the editor
    // under the cursor.
    const bool samePage = !m_editingPageId.isEmpty() && m_editingPageId == state.page.id;
    if (!samePage && !leaveCurrentPage()) {
        return;
    }

    m_state      = state;
    m_space      = space;
    m_editable   = editable;

    // Opening a page is never a preview of it; which view it opens in is
    // decided below.
    m_views->notPreviewing();

    m_breadcrumb->setTrail(trail);
    m_header->showFor(state, space, revisionLine, numberPrefix, editable);
    m_toolbar->showFor(state, space, publishLabel, editable);

    if (samePage && m_saving->isSaved()) {
        // Keep the editor and the cursor exactly where they are: this is the
        // redraw that follows the page's own save.
        //
        // **Unless the draft has gone** (documents-editor-fixes-spec.md
        // §2.8). Publishing turns the draft into a revision and the same
        // page is shown again from what is now stored — with no draft left
        // to describe. The status went on reading "Draft · saved 12:46"
        // under a page that had just been published, which said the one
        // thing that was no longer true.
        if (!state.page.hasDraft()) {
            m_saving->forget();
        }
        m_saving->showStatus();
        return;
    }

    const QString leftForAnother = m_editingPageId;
    m_editingPageId              = state.page.id;
    emit editingSessionChanged(leftForAnother, m_editingPageId);

    m_saving->forget();

    if (editable) {
        // §2: "A page you may edit opens directly in the editor, showing its
        // draft if it has one, otherwise its published content."
        m_views->editOn(state.page.hasDraft()
                            ? state.page.draftContent
                            : (state.hasPublished ? state.published.content : QString()));
    } else {
        // §2: "A page you may not edit ... opens in the reading view — the
        // same rendering as Preview."
        m_views->read(state.hasPublished ? state.published.content
                                         : state.page.draftContent);
    }
    m_saving->showStatus();

    // §3.2: the word for what the reader is looking at, for the two things
    // the save guard asks when a page is left in a bad state.
    m_saving->setChildWord(DocumentWords::child(space.kind));

    // §3.1: the number the headings drawn beside the text continue from.
    m_views->setPageNumber(numberPrefix);

    // §2: what Copy reference will cite. Set here, before any menu can
    // open, so the item can never describe the page before this one.
    m_references->setDocument(space);
    m_references->setPart(numberPrefix, state.page.draftTitle.isEmpty()
                                            ? m_header->title()
                                            : state.page.draftTitle);

    // §3: a page opened while reading mode is on opens in it — the toolbar
    // was just rebuilt from the page's state, which knows nothing of it.
    applyReadingMode();

    // §7: the outline follows whichever view the page landed in, and
    // numbers its headings from this page's number.
    emit outlineSourceChanged(currentEditor(), numberPrefix, space.kind);
}

void DocumentPageView::setReadingMode(bool on)
{
    m_readingMode = on;
    applyReadingMode();
}

// Applied here rather than only when it is switched, because a page opened
// while reading mode is on must open in it: showPage() rebuilds the
// toolbar from the page's own state and would otherwise bring it back.
void DocumentPageView::applyReadingMode()
{
    m_toolbar->setVisible(!m_readingMode);
    m_header->setReadingMode(m_readingMode);
    m_breadcrumb->setVisible(!m_readingMode);
    m_views->editorPage()->setReadingMode(m_readingMode);
    m_views->reader()->setReadingMode(m_readingMode);
}

void DocumentPageView::showPreview()
{
    // What the crew will see is what has been written, so the draft is saved
    // before it is shown.
    m_saving->flush();

    m_views->showPreview(m_views->content());
    m_toolbar->setPreviewing(true);
}

void DocumentPageView::backToEditing()
{
    m_views->backToEditing();
    m_toolbar->setPreviewing(false);
}

void DocumentPageView::confirmDiscardDraft()
{
    if (m_saving->askDiscardDraft()) {
        emit draftDiscardRequested();
    }
}

void DocumentPageView::flushPendingSave()
{
    m_saving->flush();
}

bool DocumentPageView::hasPendingSave() const
{
    return m_saving->isPending();
}

void DocumentPageView::noteSaveSucceeded()
{
    m_saving->noteSaved();
}

void DocumentPageView::noteSaveFailed(const QString& reason)
{
    m_saving->noteFailed(reason);
}

void DocumentPageView::startEditingWithTitleSelected()
{
    if (m_editable) {
        m_header->selectTitle();
    }
}

bool DocumentPageView::isEditing() const
{
    return m_views->isEditing();
}

bool DocumentPageView::isPreviewing() const
{
    return m_views->isPreviewing();
}

QString DocumentPageView::draftTitle() const
{
    return m_header->title();
}

QString DocumentPageView::draftContent() const
{
    return m_views->content();
}

QString DocumentPageView::editingPageId() const
{
    return m_editingPageId;
}

QString DocumentPageView::statusText() const
{
    return m_header->statusText();
}

QString DocumentPageView::headerLine() const
{
    return m_header->headerLine();
}

void DocumentPageView::hideEvent(QHideEvent* event)
{
    // Write, but never ask: a question raised while the window is closing or
    // the module is changing has nothing to go back to. A save that fails
    // here leaves the status red, which is what the reader sees on return.
    m_saving->flush();
    QWidget::hideEvent(event);
}

DocumentRichEdit* DocumentPageView::currentEditor() const
{
    return m_views->currentEditor();
}

// The five delegations to the guard. They are here rather than inline in the
// header only because the header should not have to know what a
// DocumentPageSaveGuard is to be read.
DocumentAutosave* DocumentPageView::autosave() const
{
    return m_saving->autosave();
}
