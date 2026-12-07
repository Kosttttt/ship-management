#include "modules/documents/ui/DocumentPageToolbar.h"

#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QPushButton>

DocumentPageToolbar::DocumentPageToolbar(QWidget* parent)
    : QWidget(parent)
{
    m_revision = new QLabel(QString(), this);
    m_revision->setObjectName(QStringLiteral("documentRevisionLine"));
    m_revision->setEnabled(false); // renders as secondary text

    m_edit = makeButton(tr("&Edit"), QStringLiteral("editPageButton"));

    // step4-followups-spec.md §4: Save and Cancel **where Edit is**,
    // Confluence-style. The editor had them in a row at the bottom, and the
    // developer found that row below the bottom of a maximised window; the
    // only way to keep your work should not be somewhere it can go.
    m_save = makeButton(tr("&Save"), QStringLiteral("savePageButton"));
    // Ctrl+S and Esc. Button shortcuts, so they work from anywhere in the
    // window while the button is visible — and these two are visible only
    // while editing, which is exactly the scope §4 asks for.
    m_save->setShortcut(QKeySequence::Save);

    m_cancel = makeButton(tr("Cancel"), QStringLiteral("cancelEditButton"));
    m_cancel->setShortcut(QKeySequence(Qt::Key_Escape));

    // Next to Edit (document-history-spec.md §2). Not greyed on a read-only
    // library: a vessel may read a company manual's history, and only Restore
    // is refused.
    m_history = makeButton(tr("&History"), QStringLiteral("pageHistoryButton"));

    m_publish = makeButton(tr("&Publish…"), QStringLiteral("publishPageButton"));

    // documents-layout-spec.md §2.3: Publish revision… and Revisions… live
    // here, above the page, rather than under the tree. They are about the
    // manual the page belongs to, and this is where somebody reading that
    // page is looking.
    m_publishRevision =
        makeButton(tr("Publish re&vision…"), QStringLiteral("publishRevisionButton"));
    m_revisions = makeButton(tr("Re&visions…"), QStringLiteral("recordOfRevisionsButton"));

    // documents-discoverability-spec.md §6: "Above the page, an
    // Attachments (2) toggle button as well." A second way to the right-hand
    // column, beside the strip on its own edge — §1 is a reader who folded
    // that column away and found no way back to it.
    m_attachments = makeButton(tr("Attachments"), QStringLiteral("toggleAttachmentsButton"));
    m_attachments->setCheckable(true);

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(m_revision, 1);
    row->addWidget(m_history);
    row->addWidget(m_edit);
    row->addWidget(m_save);
    row->addWidget(m_cancel);
    row->addWidget(m_publish);
    row->addWidget(m_publishRevision);
    row->addWidget(m_revisions);
    row->addWidget(m_attachments);

    connect(m_edit, &QPushButton::clicked, this, &DocumentPageToolbar::editRequested);
    connect(m_save, &QPushButton::clicked, this, &DocumentPageToolbar::saveRequested);
    connect(m_cancel, &QPushButton::clicked, this, &DocumentPageToolbar::cancelRequested);
    connect(m_history, &QPushButton::clicked, this, &DocumentPageToolbar::historyRequested);
    connect(m_publish, &QPushButton::clicked, this, &DocumentPageToolbar::publishRequested);
    connect(m_publishRevision, &QPushButton::clicked, this,
            &DocumentPageToolbar::publishRevisionRequested);
    connect(m_revisions, &QPushButton::clicked, this, &DocumentPageToolbar::revisionsRequested);

    // clicked, not toggled: setAttachmentsState() sets the check mark itself
    // whenever the column reports its own fold, and toggled would read that
    // back as a press.
    connect(m_attachments, &QPushButton::clicked, this,
            [this](bool shown) { emit attachmentsToggleRequested(shown); });

    showNothing();
}

QPushButton* DocumentPageToolbar::makeButton(const QString& text, const QString& objectName)
{
    auto* button = new QPushButton(text, this);
    button->setObjectName(objectName);
    return button;
}

void DocumentPageToolbar::showNothing()
{
    m_revision->clear();
    m_editing          = false;
    m_anyPage          = false;
    m_canPublishPage   = false;
    m_canPublishManual = false;
    m_hasRevisions     = false;

    m_edit->setEnabled(false);
    m_history->setEnabled(false);
    m_attachments->setVisible(false);
    updateButtons();
}

void DocumentPageToolbar::showFor(const DocumentPageState& state, const DocumentSpace& space,
                                  const QString& revisionLine, bool editable)
{
    m_editing = false;
    m_anyPage = true;

    // §5: a never-published page shows its draft, marked as such — so nobody
    // mistakes work in progress for the controlled document.
    m_revision->setText(revisionLine.isEmpty() ? tr("Draft — not published") : revisionLine);

    m_edit->setEnabled(editable);
    m_edit->setToolTip(editable
                           ? QString()
                           : tr("This library is managed at the office and is read-only here."));

    // History needs something published to show, and nothing else: reading it
    // is allowed wherever the page is (§2).
    m_history->setEnabled(state.hasPublished);

    // §6.2: a page of a manual has no Publish of its own — it is published
    // with the manual's next revision. The manual's own two buttons take its
    // place (§2.3).
    m_canPublishPage   = editable && !space.isManual();
    m_canPublishManual = editable && space.isManual();
    m_hasRevisions     = space.isManual();

    // Its text **or** its files: a Collection page whose only change is an
    // attached form is as publishable as one whose words changed
    // (documents-layout-spec.md §1.3). Asking hasDraft() here is what made it
    // unpublishable.
    m_publish->setEnabled(state.unpublishedChanges);

    // §6: the toggle shows for a page, with the count the column reports.
    m_attachments->setVisible(true);

    updateButtons();
}

void DocumentPageToolbar::setEditing(bool editing)
{
    m_editing = editing;
    updateButtons();
}

// §4: Edit, History, Publish… and Revisions… belong to reading; Save and
// Cancel belong to editing, in the same place. "You publish what you have
// saved", so the publishing buttons are not merely greyed while editing —
// they are gone, and cannot be pressed with half a page typed.
//
// The Attachments toggle stays in both modes: attaching a form to a page is
// part of editing it, and it is the only way back to a folded column.
void DocumentPageToolbar::updateButtons()
{
    m_save->setVisible(m_editing);
    m_cancel->setVisible(m_editing);

    m_edit->setVisible(!m_editing);
    m_history->setVisible(!m_editing);

    m_publish->setVisible(!m_editing && m_anyPage && m_canPublishPage);
    m_publishRevision->setVisible(!m_editing && m_anyPage && m_canPublishManual);
    m_revisions->setVisible(!m_editing && m_anyPage && m_hasRevisions);
}

void DocumentPageToolbar::setAttachmentsState(bool shown, int count)
{
    // §6: "an Attachments (2) toggle button" — the count on the button as
    // well as on the strip, so a reader with the column folded still knows
    // there are files.
    m_attachments->setChecked(shown);
    m_attachments->setText(tr("Attachments (%1)").arg(count));
    m_attachments->setToolTip(shown ? tr("Hide the attachments")
                                    : tr("Show the attachments"));
}
