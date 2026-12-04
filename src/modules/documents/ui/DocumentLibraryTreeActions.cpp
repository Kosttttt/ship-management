#include "modules/documents/ui/DocumentLibraryTreeActions.h"

#include "modules/documents/ui/DocumentLibraryTree.h"
#include "modules/documents/ui/DocumentLibraryTreeMenus.h"

DocumentLibraryTreeActions::DocumentLibraryTreeActions(DocumentLibraryTree&      tree,
                                                       DocumentLibraryTreeMenus& menus,
                                                       QObject*                  parent)
    : QObject(parent)
    , m_tree(tree)
    , m_menus(menus)
{
}

void DocumentLibraryTreeActions::carryOut(bool changed, bool shapeChanged)
{
    if (!changed) {
        return;
    }
    m_tree.reload();
    if (shapeChanged) {
        emit libraryChanged();
    }
}

void DocumentLibraryTreeActions::newChild()
{
    carryOut(m_menus.createPage(m_tree.contextForSelection(), /*asChild=*/false),
             /*shapeChanged=*/false);
}

void DocumentLibraryTreeActions::newGrandChild()
{
    carryOut(m_menus.createPage(m_tree.contextForSelection(), /*asChild=*/true),
             /*shapeChanged=*/false);
}

void DocumentLibraryTreeActions::newFolder()
{
    carryOut(m_menus.createFolder(m_tree.contextForSelection()));
}

void DocumentLibraryTreeActions::newDocument(SpaceKind kind)
{
    carryOut(m_menus.createDocument(m_tree.contextForSelection(), kind));
}

void DocumentLibraryTreeActions::renameSelected()
{
    carryOut(m_menus.rename(m_tree.contextForSelection()));
}

void DocumentLibraryTreeActions::moveSelected()
{
    carryOut(m_menus.moveTo(m_tree.contextForSelection()));
}

void DocumentLibraryTreeActions::deleteSelected()
{
    carryOut(m_menus.remove(m_tree.contextForSelection()));
}

void DocumentLibraryTreeActions::applyStandardFolders()
{
    carryOut(m_menus.applyStandardFolders(m_tree.contextForSelection()));
}

void DocumentLibraryTreeActions::editStandardStructure()
{
    // The standard structure is not a library, so nothing on screen changed
    // shape — Apply is what would do that, and it is a separate press.
    carryOut(m_menus.editStandardStructure(), /*shapeChanged=*/false);
}

void DocumentLibraryTreeActions::publishRevision()
{
    if (m_menus.publishRevision(m_tree.currentDocument())) {
        m_tree.reload();
        emit published();
    }
}
