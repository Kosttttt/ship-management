#include "modules/documents/ui/DocumentPageView.h"

#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentEditorToolbar.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStackedWidget>
#include <QToolBar>
#include <QVBoxLayout>

namespace {

constexpr int kReadingPage = 0;
constexpr int kEditingPage = 1;

QString revisionLine(const DocumentPageState& state)
{
    if (!state.hasPublished) {
        // §5: a never-published page shows its draft, marked as such — so
        // nobody mistakes work in progress for the controlled document.
        return DocumentPageView::tr("Draft — not published");
    }
    return DocumentPageView::tr("Rev %1 · %2")
        .arg(state.displayNumber())
        .arg(state.published.publishedAtUtc.toLocalTime().toString(
            QStringLiteral("dd MMM yyyy")));
}

} // namespace

DocumentPageView::DocumentPageView(DocumentImageStore&           images,
                                   DocumentAttachmentRepository& attachments, QWidget* parent)
    : QWidget(parent)
    , m_images(images)
{
    m_attachments = new DocumentAttachmentPanel(attachments, this);
    m_breadcrumb = new QLabel(QString(), this);
    m_breadcrumb->setObjectName(QStringLiteral("documentBreadcrumb"));
    m_breadcrumb->setWordWrap(true);
    QFont crumbFont = m_breadcrumb->font();
    crumbFont.setBold(true);
    m_breadcrumb->setFont(crumbFont);

    m_revision = new QLabel(QString(), this);
    m_revision->setObjectName(QStringLiteral("documentRevisionLine"));
    m_revision->setEnabled(false); // renders as secondary text

    m_editButton = new QPushButton(tr("&Edit"), this);
    m_editButton->setObjectName(QStringLiteral("editPageButton"));

    // Next to Edit (document-history-spec.md §2). Not greyed on a read-only
    // space: a vessel may read a company manual's history, and only Restore
    // is refused.
    m_historyButton = new QPushButton(tr("&History"), this);
    m_historyButton->setObjectName(QStringLiteral("pageHistoryButton"));

    m_publishButton = new QPushButton(tr("&Publish…"), this);
    m_publishButton->setObjectName(QStringLiteral("publishPageButton"));

    auto* headerRow = new QHBoxLayout;
    headerRow->setContentsMargins(0, 0, 0, 0);
    headerRow->addWidget(m_revision, 1);
    headerRow->addWidget(m_historyButton);
    headerRow->addWidget(m_editButton);
    headerRow->addWidget(m_publishButton);

    // The unpublished-changes bar (§5). A frame so it reads as a strip across
    // the page rather than as more text.
    m_draftBar = new QFrame(this);
    m_draftBar->setObjectName(QStringLiteral("unpublishedChangesBar"));
    m_draftBar->setFrameShape(QFrame::StyledPanel);

    m_draftBarLabel  = new QLabel(tr("This page has unpublished changes."), m_draftBar);
    m_continueButton = new QPushButton(tr("&Continue editing"), m_draftBar);
    m_continueButton->setObjectName(QStringLiteral("continueEditingButton"));
    // §4.1: "what have I changed?", in the bar that says there is something
    // to change — which is the moment the question gets asked.
    m_compareButton = new QPushButton(tr("Compare with p&ublished"), m_draftBar);
    m_compareButton->setObjectName(QStringLiteral("compareWithPublishedButton"));
    m_discardButton = new QPushButton(tr("&Discard draft"), m_draftBar);
    m_discardButton->setObjectName(QStringLiteral("discardDraftButton"));

    auto* barLayout = new QHBoxLayout(m_draftBar);
    barLayout->addWidget(m_draftBarLabel, 1);
    barLayout->addWidget(m_compareButton);
    barLayout->addWidget(m_continueButton);
    barLayout->addWidget(m_discardButton);

    // Reading: a read-only editor rather than a label, so pictures, tables
    // and lists render exactly as they will when editing.
    m_reader = new DocumentRichEdit(m_images, this);
    m_reader->setObjectName(QStringLiteral("documentReader"));
    m_reader->setReadOnly(true);

    auto* editPage   = new QWidget(this);
    m_titleEdit      = new QLineEdit(editPage);
    m_titleEdit->setObjectName(QStringLiteral("pageTitleEdit"));
    m_editor = new DocumentRichEdit(m_images, editPage);
    m_editor->setObjectName(QStringLiteral("documentEditor"));
    m_toolbar = new DocumentEditorToolbar(m_editor, editPage);

    auto* saveButton = new QPushButton(tr("&Save"), editPage);
    saveButton->setObjectName(QStringLiteral("savePageButton"));
    auto* cancelButton = new QPushButton(tr("Cancel"), editPage);
    cancelButton->setObjectName(QStringLiteral("cancelEditButton"));

    auto* editButtons = new QHBoxLayout;
    editButtons->setContentsMargins(0, 0, 0, 0);
    editButtons->addStretch();
    editButtons->addWidget(saveButton);
    editButtons->addWidget(cancelButton);

    auto* editLayout = new QVBoxLayout(editPage);
    editLayout->setContentsMargins(0, 0, 0, 0);
    editLayout->addWidget(m_titleEdit);
    editLayout->addWidget(m_toolbar->bar());
    editLayout->addWidget(m_editor, 1);
    editLayout->addLayout(editButtons);

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("documentPageStack"));
    m_stack->insertWidget(kReadingPage, m_reader);
    m_stack->insertWidget(kEditingPage, editPage);

    // The page above, its files below, in a splitter: a manual page can have
    // four forms on it or none, and how much room they get is the reader's
    // business (§1.1).
    auto* belowThePage = new QSplitter(Qt::Vertical, this);
    belowThePage->setObjectName(QStringLiteral("documentPageSplitter"));
    belowThePage->addWidget(m_stack);
    belowThePage->addWidget(m_attachments);
    belowThePage->setStretchFactor(0, 1); // the page grows, the list does not

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_breadcrumb);
    layout->addLayout(headerRow);
    layout->addWidget(m_draftBar);
    layout->addWidget(belowThePage, 1);

    connect(m_editButton, &QPushButton::clicked, this, &DocumentPageView::startEditing);
    connect(m_historyButton, &QPushButton::clicked, this, &DocumentPageView::historyRequested);
    connect(m_compareButton, &QPushButton::clicked, this,
            &DocumentPageView::compareWithPublishedRequested);
    connect(m_continueButton, &QPushButton::clicked, this, &DocumentPageView::startEditing);
    connect(m_discardButton, &QPushButton::clicked, this,
            &DocumentPageView::draftDiscardRequested);
    connect(m_publishButton, &QPushButton::clicked, this, &DocumentPageView::publishRequested);
    connect(saveButton, &QPushButton::clicked, this, &DocumentPageView::draftSaveRequested);
    connect(cancelButton, &QPushButton::clicked, this, &DocumentPageView::cancelEditing);

    showNothing(tr("Choose a space and a page on the left."));
}

void DocumentPageView::showNothing(const QString& message)
{
    m_state = DocumentPageState();
    m_space = DocumentSpace();

    m_breadcrumb->setText(message);
    m_revision->clear();
    m_editButton->setEnabled(false);
    m_historyButton->setEnabled(false);
    m_publishButton->setVisible(false);
    m_draftBar->setVisible(false);
    m_reader->clear();
    m_stack->setCurrentIndex(kReadingPage);
    m_attachments->showFor(QString(), false);
}

void DocumentPageView::showPage(const DocumentPageState& state, const DocumentSpace& space,
                                const QStringList& trail, bool editable)
{
    m_state    = state;
    m_space    = space;
    m_editable = editable;

    // "SMS Manual › Chapter 5 › 5.2 Fire Drills" (§5).
    m_breadcrumb->setText(trail.join(QStringLiteral(" › ")));
    m_revision->setText(revisionLine(state));

    m_editButton->setEnabled(editable);
    m_editButton->setToolTip(
        editable ? QString()
                 : tr("This space is managed at the office and is read-only here."));

    // History needs something published to show, and nothing else: reading it
    // is allowed wherever the page is (§2).
    m_historyButton->setEnabled(state.hasPublished);

    // §6.2: a page of a manual has no Publish of its own — it is published
    // with the manual's next revision.
    m_publishButton->setVisible(editable && !space.isManual());
    // Its text **or** its files: a Collection page whose only change is an
    // attached form is as publishable as one whose words changed
    // (documents-layout-spec.md §1.3). Asking hasDraft() here is what made
    // it unpublishable.
    m_publishButton->setEnabled(state.unpublishedChanges);

    // Reading shows the **published** content. A never-published page has
    // only its draft, which is what it shows, marked as a draft (§5).
    if (state.hasPublished) {
        m_reader->setHtml(state.published.content);
    } else {
        m_reader->setHtml(state.page.draftContent);
    }

    m_stack->setCurrentIndex(kReadingPage);

    // The files on the page, with Add/Upload/Remove greyed where the space
    // is read-only (§1.5).
    m_attachments->showFor(state.page.id, editable);

    updateBar();
}

void DocumentPageView::updateBar()
{
    // The bar is about an unpublished change to something already published.
    // On a page that has never been published there is nothing to compare it
    // against — the revision line already says "Draft — not published".
    const bool show = m_state.hasPublished && m_state.unpublishedChanges
                      && m_stack->currentIndex() == kReadingPage;
    m_draftBar->setVisible(show);
    m_continueButton->setEnabled(m_editable);
    m_discardButton->setEnabled(m_editable);
    // Comparing is reading, so it is offered even where editing is not.
    m_compareButton->setEnabled(true);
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
    // `hasDraft()` and not `unpublishedChanges` on purpose: the question
    // here is "is there draft **text** to edit", which is a different
    // question from "has this page unpublished changes". A page whose only
    // change is an attached form has no draft text, and its editor should
    // open on the published words (documents-layout-spec.md §1.3).
    if (m_state.page.hasDraft()) {
        m_titleEdit->setText(m_state.page.draftTitle);
        m_editor->setHtml(m_state.page.draftContent);
    } else if (m_state.hasPublished) {
        m_titleEdit->setText(m_state.published.title);
        m_editor->setHtml(m_state.published.content);
    } else {
        m_titleEdit->clear();
        m_editor->clear();
    }

    m_stack->setCurrentIndex(kEditingPage);
    updateBar();
    m_editor->setFocus();
}

void DocumentPageView::cancelEditing()
{
    // §5: Cancel leaves the page as it was — the draft on disk is untouched,
    // so a cancelled edit loses only what was typed since Save.
    m_stack->setCurrentIndex(kReadingPage);
    updateBar();
}

bool DocumentPageView::isEditing() const
{
    return m_stack->currentIndex() == kEditingPage;
}

QString DocumentPageView::draftTitle() const
{
    return m_titleEdit->text().trimmed();
}

QString DocumentPageView::draftContent() const
{
    return m_editor->toHtml();
}
