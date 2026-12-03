#include "modules/documents/ui/DocumentSearchNavigation.h"

#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/ui/DocumentSearchPanel.h"
#include "modules/documents/ui/DocumentSpacePanel.h"
#include "modules/documents/ui/DocumentTreePanel.h"

#include <optional>

DocumentSearchNavigation::DocumentSearchNavigation(DocumentSpaceRepository& spaces,
                                                   DocumentSpacePanel*      spacePanel,
                                                   DocumentTreePanel*       treePanel,
                                                   QObject*                 parent)
    : QObject(parent)
    , m_spaces(spaces)
    , m_spacePanel(spacePanel)
    , m_treePanel(treePanel)
{
}

void DocumentSearchNavigation::use(DocumentSearchPanel* panel)
{
    if (panel == nullptr) {
        return;
    }

    panel->setTrailResolver(
        [this](const DocumentSearchQuery::Hit& hit) { return trailFor(hit); });

    connect(panel, &DocumentSearchPanel::resultChosen, this,
            [this](const QString& spaceId, const QString& pageId, const QString&) {
                open(spaceId, pageId);
            });
}

QString DocumentSearchNavigation::trailFor(const DocumentSearchQuery::Hit& hit)
{
    // The space's name, then the page's ancestors — but only when the tree is
    // already showing that space. Reading another space's whole tree to label
    // one search result would be work nobody asked for; the space's name on
    // its own is enough to say where a result is.
    std::optional<DocumentSpace> space;
    if (!m_spaces.findById(hit.spaceId, &space) || !space.has_value()) {
        return QString();
    }

    if (m_spacePanel != nullptr && m_spacePanel->selectedSpace().id == hit.spaceId) {
        const QStringList trail = m_treePanel->trailFor(hit.pageId);
        if (trail.size() > 1) {
            // Without the page's own title, which the result already shows.
            return QStringList(trail.mid(0, trail.size() - 1)).join(QStringLiteral(" › "));
        }
    }
    return space->name;
}

void DocumentSearchNavigation::open(const QString& spaceId, const QString& pageId)
{
    if (pageId.isEmpty()) {
        return;
    }

    // Through the spaces panel, so choosing a space does everything it
    // normally does — the tree, the §4.3 editable check, all of it.
    if (m_spacePanel != nullptr && m_spacePanel->selectedSpace().id != spaceId) {
        m_spacePanel->select(spaceId);
    }

    if (m_treePanel != nullptr) {
        m_treePanel->select(pageId);
    }
    emit pageChosen(pageId);
}
