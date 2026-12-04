#include "modules/documents/ui/DocumentColumnLayout.h"

#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentLibraryPanel.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QSplitter>

namespace {

// Below this a column has effectively been dragged shut, which §6 reads as a
// fold rather than as a column nobody can get back.
constexpr int kDraggedShutWidth = 24;

// **A column cannot be dragged to zero**, because setCollapsible(false) stops
// the handle at the column's own minimum — a drop-down and a toolbar wide, in
// the library's case, which is well over 24 pixels. So the gesture §6
// describes as "dragged to zero" arrives here as a column sitting on its
// floor, and that is what this reads.
//
// Safe to read as the gesture because the only things that call it are a
// handle being dragged and the test that stands in for one: a window being
// resized never reaches here.
bool draggedShut(QWidget* column, int width)
{
    return width <= qMax(kDraggedShutWidth, column->minimumSizeHint().width());
}

} // namespace

QList<int> DocumentColumnLayout::defaultWidths()
{
    return {280, 700, 260};
}

DocumentColumnLayout::DocumentColumnLayout(QSplitter* splitter, DocumentLibraryPanel* library,
                                           DocumentAttachmentPanel* attachments,
                                           DocumentPageView*        page)
    : QObject(splitter)
    , m_splitter(splitter)
    , m_library(library)
    , m_attachments(attachments)
    , m_page(page)
{
    // §6: "dragging a side panel to zero folds it (setCollapsible(false) plus
    // an explicit fold)". Without the first half the handle hides the column
    // outright and leaves no strip; without the second the gesture does
    // nothing anybody asked for.
    for (int column = 0; column < m_splitter->count(); ++column) {
        m_splitter->setCollapsible(column, false);
    }
    connect(m_splitter, &QSplitter::splitterMoved, this,
            [this] { columnsResized(); });

    // The two ways to the right-hand column: the toggle above the page, and
    // the strip on the column's own edge. Either one moves it, and the other
    // follows.
    connect(m_page, &DocumentPageView::attachmentsToggleRequested, this,
            [this](bool shown) { m_attachments->setFoldedByUser(!shown); });
    connect(m_attachments, &DocumentAttachmentPanel::foldChanged, this, [this](bool folded) {
        m_page->setAttachmentsState(!folded, m_attachments->fileCount());
    });
}

void DocumentColumnLayout::reset()
{
    DocumentWidgetState::forgetSplitter(QStringLiteral("main"));
    m_library->setFoldedByUser(false);
    m_attachments->setFoldedByUser(false);
    m_splitter->setSizes(defaultWidths());
}

void DocumentColumnLayout::columnsResized()
{
    // setCollapsible(false) keeps the handle from going all the way, so what
    // arrives here is a column a few pixels wide — the gesture, without the
    // dead end it used to lead to.
    const QList<int> sizes = m_splitter->sizes();
    if (sizes.size() != 3) {
        return;
    }
    if (draggedShut(m_library, sizes.at(0)) && !m_library->isFolded()) {
        m_library->setFoldedByUser(true);
    }
    if (draggedShut(m_attachments, sizes.at(2)) && !m_attachments->isFolded()) {
        m_attachments->setFoldedByUser(true);
    }
}
