#pragma once

#include "modules/documents/domain/DocumentSpace.h"
#include "modules/documents/ui/DocumentLibraryNode.h"
#include "modules/documents/ui/DocumentLibraryTargets.h"

#include <QWidget>

class QAction;
class QMenu;
class QToolButton;

// **The toolbar under the Library drop-down**
// (documents-discoverability-spec.md §3):
//
//     [ New ▾ ]  [ ⋯ ]
//
// Always visible. §2's rule for this round is that **every action is
// reachable from a visible button**, with right-click kept only as a
// shortcut to the same actions — because §1 is a list of things the
// developer could not find, every one of them behind a right-click whose
// contents depended on where he clicked.
//
// Each New item names where it will create ("New folder in 'Office'"), which
// is DocumentLibraryTargets' answer, not this class's. This builds the menus
// and reports what was chosen; the tree carries it out, through the same
// DocumentLibraryActions the right-click menu uses. There is one
// implementation of each action and two ways to reach it.
class DocumentLibraryToolbar : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentLibraryToolbar(QWidget* parent = nullptr);

    // What the items should say and which of them apply. Called on every
    // selection change, so the menu is never built from a stale selection.
    void update(const DocumentLibraryNode& node, const DocumentLibraryTargets& targets,
                bool libraryEditable, bool isOffice, bool isCompanyLibrary);

    // For the tests: the items as they currently read, without opening a
    // menu. §8 asks what each item says and where it would create, which is
    // a question about these two lists.
    QList<QAction*> newItems() const;
    QList<QAction*> moreItems() const;

signals:
    void newFolderRequested();
    void newDocumentRequested(SpaceKind kind);

    // A section or page beside the selected one, and one under it. The two
    // the page menu has had since step 1, reached from a button now.
    void newChildRequested();
    void newGrandChildRequested();

    void renameRequested();
    void moveRequested();
    void deleteRequested();

    void standardFoldersRequested();
    void applyStandardFoldersRequested();

    // §6: back to the default widths, both side panels unfolded.
    void resetLayoutRequested();

private:
    void buildNewMenu();
    void buildMoreMenu();

    QToolButton* m_newButton  = nullptr;
    QToolButton* m_moreButton = nullptr;

    QMenu* m_newMenu  = nullptr;
    QMenu* m_moreMenu = nullptr;

    QAction* m_newFolder     = nullptr;
    QAction* m_newManual     = nullptr;
    QAction* m_newCollection = nullptr;
    QAction* m_newFile       = nullptr;
    QAction* m_newChild      = nullptr;
    QAction* m_newGrandChild = nullptr;

    QAction* m_rename               = nullptr;
    QAction* m_move                 = nullptr;
    QAction* m_delete               = nullptr;
    QAction* m_standardFolders      = nullptr;
    QAction* m_applyStandardFolders = nullptr;
    QAction* m_resetLayout          = nullptr;

    // The separator above the section items, hidden with them so a menu with
    // no section items has no line hanging at the bottom.
    QAction* m_childSeparator = nullptr;
};
