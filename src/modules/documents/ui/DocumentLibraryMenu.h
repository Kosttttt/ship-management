#pragma once

#include "modules/documents/domain/DocumentSpace.h"
#include "modules/documents/ui/DocumentLibraryNode.h"

#include <QObject>
#include <QPoint>

class QAction;
class QMenu;
class QWidget;

// The right-click menu on a **folder** or a **document** in the library tree
// (document-library-spec.md §5), and on the empty space of the tree, which
// means the top level of the library.
//
// "Right-click gives what applies": on a folder — New folder, New document
// (Manual / Collection / File), Rename, Move to…, Delete; on a document —
// Rename, Move to folder…, Delete. Office only on the Company library:
// Standard vessel folders…, and on a vessel library, Apply standard folders.
//
// Its own class, like DocumentTreeMenu for pages, so that the tree decides
// *what is selected* and this decides *what may be done to it* — and so that
// neither file is the 400-line one (CLAUDE.md §9).
class DocumentLibraryMenu : public QObject
{
    Q_OBJECT

public:
    explicit DocumentLibraryMenu(QObject* parent = nullptr);

    // Which items make sense for what is selected, and whether this
    // installation may change this library at all (§4).
    void update(const DocumentLibraryNode& node, bool libraryEditable, bool isCompanyLibrary,
                bool isOffice);

    void popupAt(QWidget* owner, const QPoint& globalPosition);

signals:
    void newFolderRequested();
    void newDocumentRequested(SpaceKind kind);
    void renameRequested();
    void moveRequested();
    void deleteRequested();

    // Office only (§5). The first edits the structure; the second puts it
    // into the vessel library being looked at.
    void standardFoldersRequested();
    void applyStandardFoldersRequested();

private:
    QAction* m_newFolder             = nullptr;
    // §4: the item that opens the dialog with nothing preselected.
    QAction* m_newAnyKind            = nullptr;

    QAction* m_newManual             = nullptr;
    QAction* m_newCollection         = nullptr;
    QAction* m_newFile               = nullptr;
    QAction* m_rename                = nullptr;
    QAction* m_move                  = nullptr;
    QAction* m_delete                = nullptr;
    QAction* m_standardFolders       = nullptr;
    QAction* m_applyStandardFolders  = nullptr;

    // What update() decided, so popupAt() builds the menu from one answer
    // rather than asking the questions again.
    DocumentLibraryNode m_node;
    bool                m_insideSomething     = false;
    bool                m_somethingChosen     = false;
};
