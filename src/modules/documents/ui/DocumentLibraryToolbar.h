#pragma once

#include "modules/documents/domain/DocumentSpace.h"
#include "modules/documents/ui/DocumentLibraryNode.h"
#include "modules/documents/ui/DocumentControlToolbarItems.h"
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

    // §3.7: so the screen can put the button back up when the register is
    // closed from somewhere else, without that looking like a press.
    void setRegisterShown(bool shown);

    // §3.5: the remembered setting, applied without re-emitting it.
    void setShowArchived(bool shown);
    bool showsArchived() const;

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

    // The document control register (document-control-register-spec.md).
    // §3.1, §3.5 and §3.6 act on the selected document; §4's Lists… and
    // §3.5's Show archived are about the library as a whole.
    void propertiesRequested();
    void archiveRequested();
    void unarchiveRequested();
    void recordReviewRequested();
    void listsRequested();

    // §3.7: the register replaces the middle column, and the button toggles
    // back to the document that was open.
    void registerToggled(bool shown);

    // §3.5: remembered, so a library somebody is tidying stays as they left
    // it.
    void showArchivedToggled(bool shown);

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
    // §4 of documents-polish-before-import-spec.md: New document…, which
    // opens the dialog with nothing preselected.
    QAction* m_newDocument   = nullptr;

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

    // document-control-register-spec.md §3.1, §3.5, §3.6, §4. By value:
    // it is six action pointers and two functions over them, not a widget.
    DocumentControlToolbarItems m_control;

    // §3.7, a button of its own beside New ▾ and ⋯ rather than a menu item:
    // it is the screen the whole step is for, and it stays pressed while the
    // register is showing.
    QToolButton* m_registerButton = nullptr;

    // The separator above the section items, hidden with them so a menu with
    // no section items has no line hanging at the bottom.
    QAction* m_childSeparator = nullptr;
};
