#pragma once

#include "modules/documents/data/DocumentSearchQuery.h"

#include <QObject>
#include <QString>

class DocumentSearchPanel;
class DocumentSpacePanel;
class DocumentSpaceRepository;
class DocumentTreePanel;

// Getting from a search result to the page it found
// (document-attachments-search-spec.md §2.1,
// documents-layout-spec.md §2.2, §2.3).
//
// Split from DocumentsWidget for size (CLAUDE.md §9), along a seam the layout
// round created: the search box is in the **window's header** now, contributed
// by the module, while what a result *means* is still this screen's — it owns
// the spaces and the tree, and they are what a result has to be shown in.
//
// It holds no state of its own. It is handed the two panels and asked to
// resolve a trail or open a result.
class DocumentSearchNavigation : public QObject
{
    Q_OBJECT

public:
    DocumentSearchNavigation(DocumentSpaceRepository& spaces, DocumentSpacePanel* spacePanel,
                             DocumentTreePanel* treePanel, QObject* parent = nullptr);

    // Connects the panel's results to this, and gives it the trail resolver.
    void use(DocumentSearchPanel* panel);

    // "SMS Manual › Chapter 5" for one hit.
    QString trailFor(const DocumentSearchQuery::Hit& hit);

signals:
    // That page is now the one to show. The screen re-reads it, because what
    // "show a page" means is its business and not this one's.
    void pageChosen(const QString& pageId);

private:
    void open(const QString& spaceId, const QString& pageId);

    DocumentSpaceRepository& m_spaces;
    DocumentSpacePanel*      m_spacePanel = nullptr;
    DocumentTreePanel*       m_treePanel  = nullptr;
};
