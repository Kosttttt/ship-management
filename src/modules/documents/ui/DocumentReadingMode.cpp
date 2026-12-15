#include "modules/documents/ui/DocumentReadingMode.h"

#include "modules/documents/ui/DocumentDetailView.h"
#include "modules/documents/ui/DocumentLibraryPanel.h"
#include "modules/documents/ui/DocumentSideColumn.h"
#include "modules/documents/ui/DocumentWidgetState.h"

namespace {

// A QSettings key of its own, beside the fold states: it is the same kind of
// thing — a preference about this screen, not fleet data — and so is kept
// the same way (CLAUDE.md §6 does not apply; this never syncs).
const char* const kKey = "documents/readingMode";

} // namespace

DocumentReadingMode::DocumentReadingMode(DocumentLibraryPanel* library,
                                         DocumentSideColumn* side, DocumentDetailView* detail,
                                         QWidget* screen)
    : QObject(screen)
    , m_library(library)
    , m_side(side)
    , m_detail(detail)
    , m_screen(screen)
{
}

void DocumentReadingMode::restoreRemembered()
{
    setOn(DocumentWidgetState::foldedState(QString::fromLatin1(kKey), false));
}

void DocumentReadingMode::toggle()
{
    setOn(!m_on);
}

// Esc leaves and never enters: a key that both enters and leaves is a key
// that surprises somebody who pressed it to close something else.
void DocumentReadingMode::leave()
{
    if (m_on) {
        setOn(false);
    }
}

void DocumentReadingMode::setOn(bool on)
{
    if (m_on == on) {
        return;
    }
    m_on = on;
    DocumentWidgetState::setFoldedState(QString::fromLatin1(kKey), on);
    apply();
    emit changed(m_on);
}

void DocumentReadingMode::apply()
{
    // The two side columns go whole. Their own fold states are untouched,
    // which is how §3's "everything returns exactly as it was" costs nothing.
    if (m_library != nullptr) {
        m_library->setVisible(!m_on);
    }
    if (m_side != nullptr) {
        m_side->setVisible(!m_on);
    }

    // The toolbars and the text are the detail view's business — it is the
    // one that knows which of its several views is on screen.
    if (m_detail != nullptr) {
        m_detail->setReadingMode(m_on);
    }
}
