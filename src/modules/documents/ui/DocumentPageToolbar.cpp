#include "modules/documents/ui/DocumentPageToolbar.h"

#include "modules/documents/domain/DocumentWords.h"

#include <QHBoxLayout>
#include <QKeySequence>
#include <QMenu>
#include <QPushButton>
#include <QToolButton>

DocumentPageToolbar::DocumentPageToolbar(QWidget* parent)
    : QWidget(parent)
{
    // §2: "a small button and Ctrl+S, 'save now'". Small because autosave is
    // what actually keeps the work; this is for the person who wants to press
    // something.
    m_save = makeButton(tr("&Save"), QStringLiteral("savePageButton"));
    m_save->setShortcut(QKeySequence::Save);
    m_save->setToolTip(tr("Save now (Ctrl+S). Changes also save themselves."));

    m_preview = makeButton(tr("Pre&view"), QStringLiteral("previewPageButton"));
    m_preview->setToolTip(tr("See exactly what the crew will see."));

    // §2: "Publish Rev N is the one primary button". Default, so Enter in the
    // window reaches it and it draws as the main action.
    m_publish = makeButton(tr("&Publish…"), QStringLiteral("publishPageButton"));
    m_publish->setDefault(true);

    // §2's ⋯. A menu rather than four more buttons: these are the things
    // somebody does once a month, and the mockup gives them one character of
    // width.
    m_more = new QToolButton(this);
    m_more->setObjectName(QStringLiteral("pageMoreButton"));
    m_more->setText(QStringLiteral("⋯"));
    // Its word is set by showFor(), which knows the document (§3.2).
    m_more->setPopupMode(QToolButton::InstantPopup);

    auto* menu = new QMenu(m_more);
    m_history  = menu->addAction(tr("&History…"));
    m_history->setObjectName(QStringLiteral("pageHistoryAction"));
    m_revisions = menu->addAction(tr("Re&visions…"));
    m_revisions->setObjectName(QStringLiteral("recordOfRevisionsAction"));
    m_compare = menu->addAction(tr("&Compare with published"));
    m_compare->setObjectName(QStringLiteral("compareWithPublishedAction"));
    menu->addSeparator();
    m_discardDraft = menu->addAction(tr("&Discard draft…"));
    m_discardDraft->setObjectName(QStringLiteral("discardDraftAction"));
    m_more->setMenu(menu);

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->addStretch(1);
    row->addWidget(m_save);
    row->addWidget(m_preview);
    row->addWidget(m_publish);
    row->addWidget(m_more);

    connect(m_save, &QPushButton::clicked, this, &DocumentPageToolbar::saveRequested);
    connect(m_preview, &QPushButton::clicked, this, [this] {
        if (m_previewing) {
            emit backToEditingRequested();
        } else {
            emit previewRequested();
        }
    });

    // One button, two meanings: a Collection page publishes itself, a page of
    // a Manual publishes the whole manual (§6.2 of the management spec). The
    // row knows which because showFor() was told the document's kind.
    connect(m_publish, &QPushButton::clicked, this, [this] {
        if (m_canPublishManual) {
            emit publishRevisionRequested();
        } else {
            emit publishRequested();
        }
    });

    connect(m_history, &QAction::triggered, this, &DocumentPageToolbar::historyRequested);
    connect(m_revisions, &QAction::triggered, this, &DocumentPageToolbar::revisionsRequested);
    connect(m_compare, &QAction::triggered, this,
            &DocumentPageToolbar::compareWithPublishedRequested);
    connect(m_discardDraft, &QAction::triggered, this,
            &DocumentPageToolbar::discardDraftRequested);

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
    m_previewing       = false;
    m_anyPage          = false;
    m_editable         = false;
    m_canPublishPage   = false;
    m_canPublishManual = false;

    m_history->setEnabled(false);
    m_revisions->setEnabled(false);
    m_compare->setEnabled(false);
    m_discardDraft->setEnabled(false);
    updateButtons();
}

void DocumentPageToolbar::showFor(const DocumentPageState& state, const DocumentSpace& space,
                                  const QString& publishLabel, bool editable)
{
    m_previewing = false;
    m_anyPage    = true;
    m_editable   = editable;

    // §6.2: a page of a manual has no Publish of its own — pressing Publish
    // on one publishes the manual's next revision.
    m_canPublishPage   = editable && !space.isManual();
    m_canPublishManual = editable && space.isManual();

    // §2: "It shows the number it will create."
    m_publish->setText(publishLabel.isEmpty() ? tr("&Publish…") : publishLabel);

    // §3.2: "More actions for this section" over a manual's section.
    m_more->setToolTip(tr("More actions for this %1").arg(DocumentWords::child(space.kind)));

    // **A manual's button cannot be judged from one page.** Publishing a
    // manual covers every section of it, so it is publishable when *any*
    // section has changed — which this page's state does not know. It stays
    // enabled for a Manual and the publish dialog says if there is nothing
    // pending, exactly as it did before the redesign.
    //
    // A Collection page publishes itself, so there its own state is the right
    // question. Its text **or** its files: a page whose only change is an
    // attached form is as publishable as one whose words changed
    // (documents-layout-spec.md §1.3).
    m_publish->setEnabled(space.isManual() ? true : state.unpublishedChanges);

    // Reading a history needs something to read: a published revision, or
    // an earlier copy of the draft (documents-polish-before-import-spec.md
    // §1). A vessel may read a company manual's history either way, and
    // only Restore is refused.
    //
    // **The second half was missing and it was found on screen**: gated on
    // hasPublished alone, History… was greyed out on a never-published
    // section — the one section where a lost draft cannot be recovered by
    // going back to what was published, and so the one where §1 matters
    // most. Every test of §1 called the action directly and none asked
    // whether anybody could reach it.
    m_history->setEnabled(state.hasPublished || state.hasEarlierDrafts);
    m_revisions->setEnabled(space.isManual());
    m_compare->setEnabled(state.hasPublished && state.unpublishedChanges);

    // §2: "On a never-published page it is not offered (Delete is)." Delete
    // is the tree's, which is where a section is removed.
    m_discardDraft->setEnabled(editable && state.hasPublished && state.page.hasDraft());

    updateButtons();
}

void DocumentPageToolbar::setPreviewing(bool previewing)
{
    m_previewing = previewing;
    updateButtons();
}

// §2: while previewing, the only thing to do is come back — publishing from
// a preview would mean publishing what you are only looking at, and the two
// presses are one apart.
void DocumentPageToolbar::updateButtons()
{
    m_preview->setText(m_previewing ? tr("&Back to editing") : tr("Pre&view"));
    m_preview->setVisible(m_anyPage);

    // Save is for a page that can be changed. A read-only page has nothing to
    // save and showing a dead button invites the question why.
    m_save->setVisible(m_anyPage && m_editable && !m_previewing);

    m_publish->setVisible(m_anyPage && !m_previewing
                          && (m_canPublishPage || m_canPublishManual));
    m_more->setVisible(m_anyPage && !m_previewing);
}
