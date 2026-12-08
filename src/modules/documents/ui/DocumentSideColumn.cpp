#include "modules/documents/ui/DocumentSideColumn.h"

#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentPageOutline.h"

#include <QVBoxLayout>

DocumentSideColumn::DocumentSideColumn(DocumentPageOutline*     outline,
                                       DocumentAttachmentPanel* attachments, QWidget* parent)
    : QWidget(parent)
    , m_outline(outline)
    , m_attachments(attachments)
{
    setObjectName(QStringLiteral("documentSideColumn"));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_outline);
    layout->addWidget(m_attachments);
    // §1's order: the outline is about where you are in the page, so it sits
    // beside the page; the files are about the page as a whole and sit under
    // it. The stretch is at the bottom so neither grows into empty space.
    layout->addStretch(1);

    connect(m_outline, &DocumentPageOutline::foldChanged, this,
            [this] { sectionFoldChanged(); });
    connect(m_attachments, &DocumentAttachmentPanel::foldChanged, this,
            [this] { sectionFoldChanged(); });
}

bool DocumentSideColumn::isFolded() const
{
    return m_outline->isFolded() && m_attachments->isFolded();
}

void DocumentSideColumn::setFoldedByUser(bool folded)
{
    m_outline->setFoldedByUser(folded);
    m_attachments->setFoldedByUser(folded);
}

void DocumentSideColumn::sectionFoldChanged()
{
    // The attachments panel narrows itself to its strip when it folds; the
    // column follows only when there is nothing else open in it, or an open
    // outline would be squeezed into a strip's width.
    setMaximumWidth(isFolded() ? sizeHint().width() + 8 : QWIDGETSIZE_MAX);
    emit foldChanged(isFolded());
}
