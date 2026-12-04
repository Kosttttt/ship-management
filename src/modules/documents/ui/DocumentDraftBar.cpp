#include "modules/documents/ui/DocumentDraftBar.h"

#include "modules/documents/domain/DocumentWords.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

DocumentDraftBar::DocumentDraftBar(QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("unpublishedChangesBar"));
    // A frame so it reads as a strip across the page rather than as more
    // text.
    setFrameShape(QFrame::StyledPanel);

    // Its wording is set by showFor(), which is the only thing that knows
    // whether this is a section of a manual or a page of a collection (§4).
    m_label    = new QLabel(tr("This page has unpublished changes."), this);
    m_continue = new QPushButton(tr("&Continue editing"), this);
    m_continue->setObjectName(QStringLiteral("continueEditingButton"));

    // §4.1: "what have I changed?", in the bar that says there is something
    // to change — which is the moment the question gets asked.
    m_compare = new QPushButton(tr("Compare with p&ublished"), this);
    m_compare->setObjectName(QStringLiteral("compareWithPublishedButton"));
    m_discard = new QPushButton(tr("&Discard draft"), this);
    m_discard->setObjectName(QStringLiteral("discardDraftButton"));

    auto* layout = new QHBoxLayout(this);
    layout->addWidget(m_label, 1);
    layout->addWidget(m_compare);
    layout->addWidget(m_continue);
    layout->addWidget(m_discard);

    connect(m_continue, &QPushButton::clicked, this,
            &DocumentDraftBar::continueEditingRequested);
    connect(m_compare, &QPushButton::clicked, this,
            &DocumentDraftBar::compareWithPublishedRequested);
    connect(m_discard, &QPushButton::clicked, this, &DocumentDraftBar::discardDraftRequested);
}

void DocumentDraftBar::showFor(const DocumentPageState& state, const DocumentSpace& document,
                               bool editable, bool reading)
{
    setVisible(state.hasPublished && state.unpublishedChanges && reading);

    m_label->setText(
        tr("This %1 has unpublished changes.").arg(DocumentWords::child(document.kind)));

    m_continue->setEnabled(editable);
    m_discard->setEnabled(editable);
    // Comparing is reading, so it is offered even where editing is not.
    m_compare->setEnabled(true);
}
