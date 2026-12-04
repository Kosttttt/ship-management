#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QObject>

class DocumentLibraryTree;
class DocumentLibraryTreeMenus;

// **Everything §3's New ▾ and ⋯ buttons do, and the right-click menu with
// them** (documents-discoverability-spec.md §2: every action reachable from a
// visible button).
//
// Each one takes the same snapshot of the selection the right-click menu is
// given, calls the same implementation in DocumentLibraryTreeMenus, and ends
// the same way — a reload, and a word to the screen when the library's
// *shape* changed. One way the library changes, two ways to ask for it.
//
// Split out of DocumentLibraryTree, which reached 320 lines when the toolbar
// was added (CLAUDE.md §9). The seam is the one the rule itself names: the
// tree holds the selection, the reload and what is on screen; this runs an
// action on it and tidies up afterwards.
class DocumentLibraryTreeActions : public QObject
{
    Q_OBJECT

public:
    DocumentLibraryTreeActions(DocumentLibraryTree&      tree,
                               DocumentLibraryTreeMenus& menus,
                               QObject*                  parent = nullptr);

    void newFolder();
    void newDocument(SpaceKind kind);
    void newChild();      // a section or page beside the selected one
    void newGrandChild(); // one under it
    void renameSelected();
    void moveSelected();
    void deleteSelected();
    void editStandardStructure();
    void applyStandardFolders();

    // Publish revision…, which the toolbar above the page offers
    // (documents-layout-spec.md §2.3) and which covers the whole document.
    void publishRevision();

    // The same thing as newChild(): the page toolbar's button predates §3's
    // New ▾ and still means "another one of these, here".
    void newPage() { newChild(); }

signals:
    // The library's shape changed — a folder or a document was created,
    // renamed, moved or deleted — so anything showing a name is stale. The
    // tree passes both of these on as its own.
    void libraryChanged();
    void published();

private:
    // What every action ends with: nothing if it was cancelled, and
    // otherwise a reload and, for a change of shape, the signal above. One
    // place, so that ten actions cannot end in nine different ways.
    void carryOut(bool changed, bool shapeChanged = true);

    DocumentLibraryTree&      m_tree;
    DocumentLibraryTreeMenus& m_menus;
};
