#include "modules/documents/ui/DocumentLibraryMenu.h"

#include <QAction>
#include <QMenu>
#include <QWidget>

DocumentLibraryMenu::DocumentLibraryMenu(QObject* parent)
    : QObject(parent)
{
    // QActions owned here and a QMenu built at popup time — the shape
    // DocumentTreeMenu already uses, so the two menus of this tree are built
    // the same way, and so a test can find each item by name.
    m_newFolder            = new QAction(tr("New folder…"), this);
    m_newAnyKind           = new QAction(tr("Choose a kind…"), this);
    m_newManual            = new QAction(tr("Manual…"), this);
    m_newCollection        = new QAction(tr("Collection…"), this);
    m_newFile              = new QAction(tr("File…"), this);
    m_rename               = new QAction(tr("Rename…"), this);
    m_move                 = new QAction(tr("Move to…"), this);
    m_delete               = new QAction(tr("Delete…"), this);
    m_standardFolders      = new QAction(tr("Standard vessel folders…"), this);
    m_applyStandardFolders = new QAction(tr("Apply standard folders"), this);

    m_newFolder->setObjectName(QStringLiteral("newFolderAction"));
    m_newAnyKind->setObjectName(QStringLiteral("newAnyKindAction"));
    m_newManual->setObjectName(QStringLiteral("newManualAction"));
    m_newCollection->setObjectName(QStringLiteral("newCollectionAction"));
    m_newFile->setObjectName(QStringLiteral("newFileDocumentAction"));
    m_rename->setObjectName(QStringLiteral("renameLibraryItemAction"));
    m_move->setObjectName(QStringLiteral("moveLibraryItemAction"));
    m_delete->setObjectName(QStringLiteral("deleteLibraryItemAction"));
    m_standardFolders->setObjectName(QStringLiteral("standardFoldersAction"));
    m_applyStandardFolders->setObjectName(QStringLiteral("applyStandardFoldersAction"));

    connect(m_newFolder, &QAction::triggered, this, &DocumentLibraryMenu::newFolderRequested);
    connect(m_newAnyKind, &QAction::triggered, this,
            [this] { emit newDocumentRequested(SpaceKind::Unset); });
    connect(m_newManual, &QAction::triggered, this,
            [this] { emit newDocumentRequested(SpaceKind::Manual); });
    connect(m_newCollection, &QAction::triggered, this,
            [this] { emit newDocumentRequested(SpaceKind::Collection); });
    connect(m_newFile, &QAction::triggered, this,
            [this] { emit newDocumentRequested(SpaceKind::File); });
    connect(m_rename, &QAction::triggered, this, &DocumentLibraryMenu::renameRequested);
    connect(m_move, &QAction::triggered, this, &DocumentLibraryMenu::moveRequested);
    connect(m_delete, &QAction::triggered, this, &DocumentLibraryMenu::deleteRequested);
    connect(m_standardFolders, &QAction::triggered, this,
            &DocumentLibraryMenu::standardFoldersRequested);
    connect(m_applyStandardFolders, &QAction::triggered, this,
            &DocumentLibraryMenu::applyStandardFoldersRequested);
}

void DocumentLibraryMenu::update(const DocumentLibraryNode& node, bool libraryEditable,
                                 bool isCompanyLibrary, bool isOffice)
{
    m_node = node;

    // New folder and New document make a thing *inside* what is selected, so
    // they apply to a folder and to the library's top level (nothing
    // selected) — but not to a document, which holds pages rather than
    // documents.
    m_insideSomething = node.isNone() || node.isFolder();

    // Rename, Move and Delete act on the thing itself, so they need one.
    m_somethingChosen = node.isFolder() || node.isDocument();

    m_newFolder->setEnabled(libraryEditable);
    m_newAnyKind->setEnabled(libraryEditable);
    m_newManual->setEnabled(libraryEditable);
    m_newCollection->setEnabled(libraryEditable);
    m_newFile->setEnabled(libraryEditable);
    m_rename->setEnabled(libraryEditable);
    m_move->setEnabled(libraryEditable);
    m_delete->setEnabled(libraryEditable);
    m_applyStandardFolders->setEnabled(libraryEditable);

    // §5: "Move to…" on a folder, "Move to folder…" on a document. The same
    // dialog; the wording says what is being moved.
    m_move->setText(node.isDocument() ? tr("Move to folder…") : tr("Move to…"));

    // §5, office only: editing the standard structure belongs with the
    // Company library, and applying it belongs with a vessel's.
    // Kept on the actions themselves rather than in two bools beside them, so
    // there is one answer to "is this offered here" and a test can ask it
    // without opening a menu.
    m_standardFolders->setVisible(isOffice && isCompanyLibrary);
    m_applyStandardFolders->setVisible(isOffice && !isCompanyLibrary);
}

void DocumentLibraryMenu::popupAt(QWidget* owner, const QPoint& globalPosition)
{
    QMenu menu(owner);

    if (m_insideSomething) {
        menu.addAction(m_newFolder);

        // One sub-menu rather than three top-level items: "New document" is
        // one decision with three answers, and the three kinds are what §2
        // is about.
        QMenu* newDocument = menu.addMenu(tr("New document"));
        newDocument->setEnabled(m_newManual->isEnabled());

        // §4 of documents-polish-before-import-spec.md: the first item
        // opens the dialog with nothing chosen, for somebody who does not
        // know which of the three they want; the three below preselect.
        newDocument->addAction(m_newAnyKind);
        newDocument->addSeparator();
        newDocument->addAction(m_newManual);
        newDocument->addAction(m_newCollection);
        newDocument->addAction(m_newFile);
    }

    if (m_somethingChosen) {
        if (m_insideSomething) {
            menu.addSeparator();
        }
        menu.addAction(m_rename);
        menu.addAction(m_move);
        menu.addAction(m_delete);
    }

    if (m_standardFolders->isVisible() || m_applyStandardFolders->isVisible()) {
        menu.addSeparator();
        if (m_standardFolders->isVisible()) {
            menu.addAction(m_standardFolders);
        }
        if (m_applyStandardFolders->isVisible()) {
            menu.addAction(m_applyStandardFolders);
        }
    }

    if (menu.isEmpty()) {
        return; // nothing applies here, so no empty box under the pointer
    }
    menu.exec(globalPosition);
}
