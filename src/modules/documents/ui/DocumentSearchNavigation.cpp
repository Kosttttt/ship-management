#include "modules/documents/ui/DocumentSearchNavigation.h"

#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/ui/DocumentLibrarySelector.h"
#include "modules/documents/ui/DocumentLibraryTree.h"
#include "modules/documents/ui/DocumentSearchPanel.h"

#include <optional>

DocumentSearchNavigation::DocumentSearchNavigation(DocumentSpaceRepository& spaces,
                                                   DocumentLibrarySelector* selector,
                                                   DocumentLibraryTree*     tree,
                                                   QObject*                 parent)
    : QObject(parent)
    , m_spaces(spaces)
    , m_selector(selector)
    , m_tree(tree)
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
    // The document's name, then the page's ancestors — but only when the tree
    // is already showing that document. Reading another document's whole tree
    // to label one search result would be work nobody asked for; the
    // document's name on its own is enough to say where a result is.
    std::optional<DocumentSpace> document;
    if (!m_spaces.findById(hit.spaceId, &document) || !document.has_value()) {
        return QString();
    }

    if (m_tree != nullptr && !hit.pageId.isEmpty()
        && m_tree->currentDocument().id == hit.spaceId) {
        DocumentLibraryNode node;
        node.kind       = DocumentLibraryNode::Kind::Page;
        node.id         = hit.pageId;
        node.documentId = hit.spaceId;

        const QStringList trail = m_tree->trailFor(node);
        if (trail.size() > 1) {
            // Without the page's own title, which the result already shows.
            return QStringList(trail.mid(0, trail.size() - 1)).join(QStringLiteral(" › "));
        }
    }
    return document->name;
}

void DocumentSearchNavigation::open(const QString& spaceId, const QString& pageId)
{
    // §3.8: a result found by its document number is the document itself and
    // has no page — so it opens the document, which is what somebody who
    // typed a document number asked for.
    if (spaceId.isEmpty()) {
        return;
    }

    std::optional<DocumentSpace> document;
    if (!m_spaces.findById(spaceId, &document) || !document.has_value()) {
        // Refused or gone. The repository is what decides whether this
        // installation may see it (§4), and a result it will not hand over
        // is one this screen cannot open.
        return;
    }

    // The library first: a result in the Company library while a vessel
    // library is on screen has to switch the drop-down, which switches the
    // tree (§5).
    if (m_selector != nullptr && m_selector->selectedVesselId() != document->vesselId) {
        m_selector->select(document->vesselId);
    }

    if (m_tree != nullptr) {
        if (pageId.isEmpty()) {
            m_tree->select(spaceId, /*isFolder=*/false);
        } else {
            // Which also switches document if the result is in another one.
            m_tree->selectPage(spaceId, pageId);
        }
    }
    emit pageChosen(pageId);
}
