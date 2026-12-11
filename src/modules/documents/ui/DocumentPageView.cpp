#include "modules/documents/ui/DocumentPageView.h"

#include "modules/documents/domain/DocumentWords.h"

#include "modules/documents/ui/DocumentPageEditor.h"
#include "modules/documents/ui/DocumentPageHeader.h"
#include "modules/documents/ui/DocumentPageSaveGuard.h"
#include "modules/documents/ui/DocumentPageToolbar.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QFont>
#include <QLabel>
#include <QHideEvent>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {

constexpr int kReadingPage = 0;
constexpr int kEditingPage = 1;

} // namespace

DocumentPageView::DocumentPageView(DocumentImageStore& images, QWidget* parent)
    : QWidget(parent)
    , m_images(images)
{
    m_breadcrumb = new QLabel(QString(), this);
    m_breadcrumb->setObjectName(QStringLiteral("documentBreadcrumb"));
    m_breadcrumb->setWordWrap(true);
    QFont crumbFont = m_breadcrumb->font();
    crumbFont.setBold(true);
    m_breadcrumb->setFont(crumbFont);

    m_header  = new DocumentPageHeader(this);
    m_toolbar = new DocumentPageToolbar(this);

    // Reading is a read-only editor rather than a label, so pictures, tables
    // and boxes render exactly as they do while being written — which is what
    // makes Preview worth trusting (§2).
    m_reader = new DocumentRichEdit(m_images, this);
    m_reader->setObjectName(QStringLiteral("documentReader"));
    m_reader->setReadOnly(true);

    m_editorPage = new DocumentPageEditor(m_images, this);

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("documentPageStack"));
    m_stack->insertWidget(kReadingPage, m_reader);
    m_stack->insertWidget(kEditingPage, m_editorPage);

    m_saving = new DocumentPageSaveGuard(m_header, m_toolbar, m_editorPage, this);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_breadcrumb);
    layout->addWidget(m_header);
    layout->addWidget(m_toolbar);
    layout->addWidget(m_stack, 1);

    // The page the text belongs to is this view's to know, not the guard's
    // (§9.2): the guard says "write now", this adds which page and what text.
    connect(m_saving, &DocumentPageSaveGuard::saveNow, this, [this] {
        if (m_editingPageId.isEmpty()) {
            return;
        }
        emit draftSaveRequested(m_editingPageId, m_header->title(), m_editorPage->content());
    });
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
    if (m_saving->isPending() && !m_editingPageId.isEmpty()) {
        emit draftSaveRequested(m_editingPageId, m_header->title(), m_editorPage->content());
    }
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
    m_previewing    = false;
    m_editingPageId.clear();
    m_saving->forget();

    m_breadcrumb->setText(message);
    m_header->showNothing(QString());
    m_toolbar->showNothing();
    m_reader->clear();
    m_stack->setCurrentIndex(kReadingPage);

    emit outlineSourceChanged(nullptr, QString());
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
    m_previewing = false;

    m_breadcrumb->setText(trail.join(QStringLiteral(" › ")));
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

    m_editingPageId = state.page.id;
    m_saving->forget();

    if (editable) {
        // §2: "A page you may edit opens directly in the editor, showing its
        // draft if it has one, otherwise its published content."
        openEditorOn(state);
    } else {
        // §2: "A page you may not edit ... opens in the reading view — the
        // same rendering as Preview."
        m_reader->setHtml(state.hasPublished ? state.published.content
                                             : state.page.draftContent);
        m_stack->setCurrentIndex(kReadingPage);
    }
    m_saving->showStatus();

    // §3.2: the word for what the reader is looking at, for the two things
    // the save guard asks when a page is left in a bad state.
    m_saving->setChildWord(DocumentWords::child(space.kind));

    // §3.1: the page's own number, which the numbers drawn beside its
    // headings continue from. Given to both views, because Preview and the
    // reading view have to show the same numbers as the editor.
    m_editorPage->editor()->setPageNumber(numberPrefix);
    m_reader->setPageNumber(numberPrefix);

    // §7: the outline follows whichever view the page landed in, and
    // numbers its headings from this page's number.
    emit outlineSourceChanged(currentEditor(), numberPrefix);
}

void DocumentPageView::openEditorOn(const DocumentPageState& state)
{
    if (state.page.hasDraft()) {
        m_editorPage->startFrom(state.page.draftContent);
    } else if (state.hasPublished) {
        m_editorPage->startFrom(state.published.content);
    } else {
        m_editorPage->startFrom(QString());
    }
    m_stack->setCurrentIndex(kEditingPage);
}

void DocumentPageView::showPreview()
{
    // What the crew will see is what has been written, so the draft is saved
    // before it is shown.
    m_saving->flush();

    m_previewing = true;
    m_reader->setHtml(m_editorPage->content());
    m_stack->setCurrentIndex(kReadingPage);
    m_toolbar->setPreviewing(true);
}

void DocumentPageView::backToEditing()
{
    m_previewing = false;
    m_stack->setCurrentIndex(kEditingPage);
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
    return m_stack->currentIndex() == kEditingPage;
}

bool DocumentPageView::isPreviewing() const
{
    return m_previewing;
}

QString DocumentPageView::draftTitle() const
{
    return m_header->title();
}

QString DocumentPageView::draftContent() const
{
    return m_editorPage->content();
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
    return m_stack->currentIndex() == kEditingPage ? m_editorPage->editor() : m_reader;
}

// The five delegations to the guard. They are here rather than inline in the
// header only because the header should not have to know what a
// DocumentPageSaveGuard is to be read.
DocumentAutosave* DocumentPageView::autosave() const
{
    return m_saving->autosave();
}
