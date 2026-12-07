#include "modules/documents/ui/DocumentPageView.h"

#include "modules/documents/ui/DocumentDraftBar.h"
#include "modules/documents/ui/DocumentPageEditor.h"
#include "modules/documents/ui/DocumentPageToolbar.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QFont>
#include <QLabel>
#include <QMessageBox>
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

    m_toolbar = new DocumentPageToolbar(this);

    // The unpublished-changes bar (§5), a strip of its own.
    m_draftBar = new DocumentDraftBar(this);

    // Reading: a read-only editor rather than a label, so pictures, tables
    // and lists render exactly as they will when editing.
    m_reader = new DocumentRichEdit(m_images, this);
    m_reader->setObjectName(QStringLiteral("documentReader"));
    m_reader->setReadOnly(true);

    m_editorPage = new DocumentPageEditor(m_images, this);

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("documentPageStack"));
    m_stack->insertWidget(kReadingPage, m_reader);
    m_stack->insertWidget(kEditingPage, m_editorPage);

    // document-library-spec.md §5 moves the Attachments list out of this
    // widget and into a column of its own on the right, so the page gets the
    // full height. The screen owns that panel now and tells it which page to
    // show — which is why there is no vertical splitter here any more.

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_breadcrumb);
    layout->addWidget(m_toolbar);
    layout->addWidget(m_draftBar);
    layout->addWidget(m_stack, 1);

    // §4: both routes to each action meet here — the header button and the
    // key pressed inside the editor — so there is one implementation of
    // "save" and one of "cancel, asking first".
    connect(m_toolbar, &DocumentPageToolbar::editRequested, this,
            &DocumentPageView::startEditing);
    connect(m_toolbar, &DocumentPageToolbar::saveRequested, this,
            &DocumentPageView::draftSaveRequested);
    connect(m_toolbar, &DocumentPageToolbar::cancelRequested, this,
            &DocumentPageView::cancelEditing);
    connect(m_editorPage, &DocumentPageEditor::saveRequested, this,
            &DocumentPageView::draftSaveRequested);
    connect(m_editorPage, &DocumentPageEditor::cancelled, this,
            &DocumentPageView::cancelEditing);

    // Passed straight on: what each of these means is the screen's business.
    connect(m_toolbar, &DocumentPageToolbar::historyRequested, this,
            &DocumentPageView::historyRequested);
    connect(m_toolbar, &DocumentPageToolbar::publishRequested, this,
            &DocumentPageView::publishRequested);
    connect(m_toolbar, &DocumentPageToolbar::publishRevisionRequested, this,
            &DocumentPageView::publishRevisionRequested);
    connect(m_toolbar, &DocumentPageToolbar::revisionsRequested, this,
            &DocumentPageView::revisionsRequested);
    connect(m_toolbar, &DocumentPageToolbar::attachmentsToggleRequested, this,
            &DocumentPageView::attachmentsToggleRequested);

    connect(m_draftBar, &DocumentDraftBar::compareWithPublishedRequested, this,
            &DocumentPageView::compareWithPublishedRequested);
    connect(m_draftBar, &DocumentDraftBar::continueEditingRequested, this,
            &DocumentPageView::startEditing);
    connect(m_draftBar, &DocumentDraftBar::discardDraftRequested, this,
            &DocumentPageView::draftDiscardRequested);

    showNothing(tr("Choose a document on the left."));
}

void DocumentPageView::showNothing(const QString& message)
{
    m_state = DocumentPageState();
    m_space = DocumentSpace();

    m_breadcrumb->setText(message);
    m_toolbar->showNothing();
    m_draftBar->setVisible(false);
    m_reader->clear();
    m_stack->setCurrentIndex(kReadingPage);
}

void DocumentPageView::showPage(const DocumentPageState& state, const DocumentSpace& space,
                                const QString& revisionLine, const QStringList& trail,
                                bool editable)
{
    m_state    = state;
    m_space    = space;
    m_editable = editable;

    // "SMS Manual › Chapter 5 › 5.2 Fire Drills" (§5).
    m_breadcrumb->setText(trail.join(QStringLiteral(" › ")));
    m_toolbar->showFor(state, space, revisionLine, editable);

    // Reading shows the **published** content. A never-published page has
    // only its draft, which is what it shows, marked as a draft (§5).
    if (state.hasPublished) {
        m_reader->setHtml(state.published.content);
    } else {
        m_reader->setHtml(state.page.draftContent);
    }

    m_stack->setCurrentIndex(kReadingPage);
    updateBar();
}

void DocumentPageView::updateBar()
{
    m_draftBar->showFor(m_state, m_space, m_editable,
                        m_stack->currentIndex() == kReadingPage);
}

void DocumentPageView::startEditing()
{
    if (!m_editable) {
        return;
    }

    // Edit starts from the draft when there is one, and from the published
    // content otherwise — which is what "after publishing, the draft is
    // cleared and the published content is what Edit starts from" means
    // (§6.2).
    //
    // `hasDraft()` and not `unpublishedChanges` on purpose: the question here
    // is "is there draft **text** to edit", which is a different question
    // from "has this page unpublished changes". A page whose only change is
    // an attached form has no draft text, and its editor should open on the
    // published words (documents-layout-spec.md §1.3).
    if (m_state.page.hasDraft()) {
        m_editorPage->startFrom(m_state.page.draftTitle, m_state.page.draftContent);
    } else if (m_state.hasPublished) {
        m_editorPage->startFrom(m_state.published.title, m_state.published.content);
    } else {
        m_editorPage->startFrom(QString(), QString());
    }

    m_stack->setCurrentIndex(kEditingPage);
    m_toolbar->setEditing(true);
    updateBar();
}

void DocumentPageView::startEditingWithTitleSelected()
{
    startEditing();
    if (isEditing()) { // startEditing() refuses a read-only library
        m_editorPage->selectTitle();
    }
}

void DocumentPageView::cancelEditing()
{
    // §4: "Esc for Cancel with the existing 'discard changes?' question if
    // anything was typed." Asked here rather than in the editor, because the
    // editor reports what happened and this view decides what it means — and
    // because Cancel and Esc both arrive at this one function.
    //
    // Nothing typed, nothing to ask about: a page opened and closed again
    // should not interrogate anybody.
    if (m_editorPage->hasUnsavedEdits()) {
        QMessageBox confirm(this);
        confirm.setIcon(QMessageBox::Question);
        confirm.setWindowTitle(tr("Discard changes?"));
        confirm.setText(tr("Throw away what you have typed since you last saved?"));
        confirm.setInformativeText(
            tr("The page goes back to the way it was. This cannot be undone."));
        confirm.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        confirm.setDefaultButton(QMessageBox::No);
        if (confirm.exec() != QMessageBox::Yes) {
            return; // still editing, nothing lost
        }
    }

    // §5 of the management spec: Cancel leaves the page as it was — the draft
    // on disk is untouched, so a cancelled edit loses only what was typed
    // since Save.
    m_stack->setCurrentIndex(kReadingPage);
    m_toolbar->setEditing(false);
    updateBar();
}

bool DocumentPageView::isEditing() const
{
    return m_stack->currentIndex() == kEditingPage;
}

QString DocumentPageView::draftTitle() const
{
    return m_editorPage->title();
}

QString DocumentPageView::draftContent() const
{
    return m_editorPage->content();
}

void DocumentPageView::setAttachmentsState(bool shown, int count)
{
    m_toolbar->setAttachmentsState(shown, count);
}
