#pragma once

#include "modules/documents/data/DocumentSearchQuery.h"

#include <QObject>
#include <QString>

class DocumentLibrarySelector;
class DocumentLibraryTree;
class DocumentSearchPanel;
class DocumentSpaceRepository;

// Getting from a search result to the page it found
// (document-attachments-search-spec.md §2.1,
// documents-layout-spec.md §2.2, §2.3).
//
// Split from DocumentsWidget for size (CLAUDE.md §9), along a seam the layout
// round created: the search box is in the **window's header** now, contributed
// by the module, while what a result *means* is still this screen's — it owns
// the library drop-down and the tree, and they are what a result has to be
// shown in.
//
// document-library-spec.md §5 adds a step: search covers **both** libraries
// this installation can see, so a result may be in the library that is not on
// screen. Opening one switches the drop-down first and the tree follows.
//
// It holds no state of its own. It is handed the drop-down and the tree and
// asked to resolve a trail or open a result.
class DocumentSearchNavigation : public QObject
{
    Q_OBJECT

public:
    DocumentSearchNavigation(DocumentSpaceRepository& spaces,
                             DocumentLibrarySelector* selector, DocumentLibraryTree* tree,
                             QObject* parent = nullptr);

    // Connects the panel's results to this, and gives it the trail resolver.
    void use(DocumentSearchPanel* panel);

    // "Deck Manual › Chapter 5" for one hit.
    QString trailFor(const DocumentSearchQuery::Hit& hit);

signals:
    // That page is now the one to show. The screen re-reads it, because what
    // "show a page" means is its business and not this one's.
    void pageChosen(const QString& pageId);

private:
    void open(const QString& spaceId, const QString& pageId);

    DocumentSpaceRepository& m_spaces;
    DocumentLibrarySelector* m_selector = nullptr;
    DocumentLibraryTree*     m_tree     = nullptr;
};
