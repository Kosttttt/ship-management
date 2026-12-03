#pragma once

#include "modules/documents/domain/DocumentFolder.h"

#include <QDialog>
#include <QList>
#include <QString>

class DocumentStandardFolders;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

// **Standard vessel folders…** — the folder structure every vessel library
// starts with, edited by the office (document-library-spec.md §5).
//
// It edits the structure itself, not any library: nothing here moves or
// removes a folder a ship already has. Applying it is a separate action, and
// deliberately so — a ship that has filed two years of certificates under a
// folder it renamed should not have that undone from the office by somebody
// tidying a template.
//
// Office only. The dialog greys nothing for a vessel installation, because a
// vessel never gets this far: the menu item is not offered, and
// DocumentStandardFolders refuses the write as well (§4).
class DocumentStandardFoldersDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DocumentStandardFoldersDialog(DocumentStandardFolders& folders,
                                           QWidget*                 parent = nullptr);

    // Whether anything was changed, so the caller knows whether to re-read
    // what it was showing.
    bool wasChanged() const { return m_changed; }

private:
    void reload();
    void updateButtons();

    // The selected folder's id, empty when the selection is nothing — which
    // is what "New top-level folder" acts on.
    QString selectedId() const;
    QString selectedName() const;

    void createFolder(bool asChild);
    void renameFolder();
    void deleteFolder();

    DocumentStandardFolders& m_folders;

    QTreeWidget* m_tree          = nullptr;
    QPushButton* m_newButton     = nullptr;
    QPushButton* m_newSubButton  = nullptr;
    QPushButton* m_renameButton  = nullptr;
    QPushButton* m_deleteButton  = nullptr;

    QList<DocumentStandardFolder> m_loaded;
    bool                          m_changed = false;
};
