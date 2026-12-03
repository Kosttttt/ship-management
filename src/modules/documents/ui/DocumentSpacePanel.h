#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QString>
#include <QWidget>

class DocumentPageRemovals;
class DocumentSpaceRepository;
class QAction;
class QComboBox;
class QToolButton;

// The spaces list, top left (document-management-spec.md §5): company spaces
// first, then vessel spaces, with New Space…, Rename and Delete.
//
// Its own widget so the screen that puts the three panels together stays
// something a person can read (CLAUDE.md §9). It asks the repository what may
// be done and greys its own buttons accordingly; the repository refuses
// regardless, which is where the rule actually lives (§4.3).
class DocumentSpacePanel : public QWidget
{
    Q_OBJECT

public:
    DocumentSpacePanel(DocumentSpaceRepository& spaces, DocumentPageRemovals& removals,
                       QWidget* parent = nullptr);

    // Re-reads the list, keeping the selection by id where it still exists —
    // by id rather than by row, because adding a space shifts the rows.
    void reload();

    // The selected space, or an empty one when nothing is selected.
    DocumentSpace selectedSpace() const;

    // Selects one space by id, as a search result does when the page it
    // found is in a space the tree is not showing
    // (document-attachments-search-spec.md §2.1). Does nothing when that
    // space is not visible here, which is the §4.3 answer.
    void select(const QString& spaceId);

signals:
    // The selection changed, or the list was rebuilt under it.
    void spaceSelected(const QString& spaceId);

    // The [+] beside the drop-down (§2.3). A page belongs to the tree, not
    // to this panel, so the screen routes this to the tree's own New page.
    void newPageRequested();

private:
    void createSpace();
    void renameSpace();
    void deleteSpace();
    void updateButtons();

    DocumentSpaceRepository& m_spaces;
    // Deleting a space takes its pages with it, which is a removal.
    DocumentPageRemovals&    m_removals;

    // §2.3: a drop-down, not a list, with the space's own actions behind a
    // [...] menu beside it.
    QComboBox*   m_list            = nullptr;
    QToolButton* m_newPageButton   = nullptr;
    QToolButton* m_spaceMenuButton = nullptr;
    QAction*     m_newButton       = nullptr;
    QAction*     m_renameButton    = nullptr;
    QAction*     m_deleteButton    = nullptr;

    QList<DocumentSpace> m_loaded;
};
