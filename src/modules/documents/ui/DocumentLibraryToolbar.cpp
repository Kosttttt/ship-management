#include "modules/documents/ui/DocumentLibraryToolbar.h"

#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/ui/DocumentKindIcons.h"

#include <QAction>
#include <QHBoxLayout>
#include <QMenu>
#include <QToolButton>

DocumentLibraryToolbar::DocumentLibraryToolbar(QWidget* parent)
    : QWidget(parent)
{
    buildNewMenu();
    buildMoreMenu();

    m_newButton = new QToolButton(this);
    m_newButton->setObjectName(QStringLiteral("libraryNewButton"));
    m_newButton->setText(tr("New"));
    m_newButton->setToolTip(tr("Create a folder, a document, or a section"));
    m_newButton->setPopupMode(QToolButton::InstantPopup);
    m_newButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_newButton->setMenu(m_newMenu);

    m_moreButton = new QToolButton(this);
    m_moreButton->setObjectName(QStringLiteral("libraryMoreButton"));
    m_moreButton->setText(QStringLiteral("⋯"));
    m_moreButton->setToolTip(
        tr("Properties, review, archive, the lists, and the standard folders"));
    m_moreButton->setPopupMode(QToolButton::InstantPopup);
    m_moreButton->setMenu(m_moreMenu);

    // §3.7: "A Register button beside New ▾ and ⋯". Checkable, because it
    // is a view the middle column is either showing or not — a button that
    // opened something and then did nothing on a second press would leave
    // somebody with no way back.
    m_registerButton = new QToolButton(this);
    m_registerButton->setObjectName(QStringLiteral("libraryRegisterButton"));
    m_registerButton->setText(tr("Register"));
    m_registerButton->setToolTip(
        tr("Every document in this library, with its number, revision and review date"));
    m_registerButton->setCheckable(true);

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(m_newButton);
    row->addWidget(m_moreButton);
    row->addWidget(m_registerButton);
    row->addStretch();

    // clicked rather than toggled, for the reason Show archived gives below:
    // setChecked() from the screen must not read as a press.
    connect(m_registerButton, &QToolButton::clicked, this,
            [this](bool checked) { emit registerToggled(checked); });
}

void DocumentLibraryToolbar::setRegisterShown(bool shown)
{
    m_registerButton->setChecked(shown);
}

void DocumentLibraryToolbar::setShowArchived(bool shown)
{
    m_control.showArchived->setChecked(shown);
}

bool DocumentLibraryToolbar::showsArchived() const
{
    return m_control.showArchived->isChecked();
}

void DocumentLibraryToolbar::buildNewMenu()
{
    m_newMenu = new QMenu(this);
    m_newMenu->setObjectName(QStringLiteral("libraryNewMenu"));

    // The texts are set by update(), which is the only thing that knows
    // where each one would create. Created with a placeholder rather than
    // empty so that a menu shown before the first update is still readable.
    m_newFolder     = m_newMenu->addAction(tr("New folder"));

    // §4 of documents-polish-before-import-spec.md: one item for somebody
    // who does not yet know which of the three they want — it opens the
    // dialog that explains them. First of the three, because it is the one
    // that answers a question rather than assuming the answer.
    m_newDocument   = m_newMenu->addAction(tr("New document…"));

    m_newManual     = m_newMenu->addAction(tr("New Manual…"));
    m_newCollection = m_newMenu->addAction(tr("New Collection…"));
    m_newFile       = m_newMenu->addAction(tr("New File document…"));

    m_newFolder->setIcon(DocumentKindIcons::folder());
    m_newManual->setIcon(DocumentKindIcons::forKind(SpaceKind::Manual));
    m_newCollection->setIcon(DocumentKindIcons::forKind(SpaceKind::Collection));
    m_newFile->setIcon(DocumentKindIcons::forKind(SpaceKind::File));

    m_childSeparator = m_newMenu->addSeparator();
    m_newChild       = m_newMenu->addAction(tr("New section"));
    m_newGrandChild  = m_newMenu->addAction(tr("New subsection"));

    m_newFolder->setObjectName(QStringLiteral("toolbarNewFolderAction"));
    m_newDocument->setObjectName(QStringLiteral("toolbarNewDocumentAction"));
    m_newManual->setObjectName(QStringLiteral("toolbarNewManualAction"));
    m_newCollection->setObjectName(QStringLiteral("toolbarNewCollectionAction"));
    m_newFile->setObjectName(QStringLiteral("toolbarNewFileAction"));
    m_newChild->setObjectName(QStringLiteral("toolbarNewChildAction"));
    m_newGrandChild->setObjectName(QStringLiteral("toolbarNewGrandChildAction"));

    connect(m_newFolder, &QAction::triggered, this,
            &DocumentLibraryToolbar::newFolderRequested);
    // §4: the three kinds now *preselect* in that dialog rather than
    // deciding on their own, so all four items go through one signal.
    connect(m_newDocument, &QAction::triggered, this,
            [this] { emit newDocumentRequested(SpaceKind::Unset); });
    connect(m_newManual, &QAction::triggered, this,
            [this] { emit newDocumentRequested(SpaceKind::Manual); });
    connect(m_newCollection, &QAction::triggered, this,
            [this] { emit newDocumentRequested(SpaceKind::Collection); });
    connect(m_newFile, &QAction::triggered, this,
            [this] { emit newDocumentRequested(SpaceKind::File); });
    connect(m_newChild, &QAction::triggered, this,
            &DocumentLibraryToolbar::newChildRequested);
    connect(m_newGrandChild, &QAction::triggered, this,
            &DocumentLibraryToolbar::newGrandChildRequested);
}

void DocumentLibraryToolbar::buildMoreMenu()
{
    m_moreMenu = new QMenu(this);
    m_moreMenu->setObjectName(QStringLiteral("libraryMoreMenu"));

    m_rename = m_moreMenu->addAction(tr("Rename…"));
    m_move   = m_moreMenu->addAction(tr("Move to…"));
    m_delete = m_moreMenu->addAction(tr("Delete…"));
    m_moreMenu->addSeparator();

    // document-control-register-spec.md §3.1, §3.5, §3.6 and §4, in a
    // struct of their own beside this file (CLAUDE.md §9).
    m_control.addTo(m_moreMenu);
    m_moreMenu->addSeparator();
    m_standardFolders      = m_moreMenu->addAction(tr("Standard vessel folders…"));
    m_applyStandardFolders = m_moreMenu->addAction(tr("Apply standard folders"));
    m_moreMenu->addSeparator();
    m_resetLayout = m_moreMenu->addAction(tr("Reset layout"));

    m_rename->setObjectName(QStringLiteral("toolbarRenameAction"));
    m_move->setObjectName(QStringLiteral("toolbarMoveAction"));
    m_delete->setObjectName(QStringLiteral("toolbarDeleteAction"));
    m_standardFolders->setObjectName(QStringLiteral("toolbarStandardFoldersAction"));
    m_applyStandardFolders->setObjectName(QStringLiteral("toolbarApplyStandardFoldersAction"));
    m_resetLayout->setObjectName(QStringLiteral("toolbarResetLayoutAction"));

    // §6: always offered, and never greyed. It changes nothing in the
    // database, so a read-only library is no reason to withhold it — it is
    // the way back from a panel folded into a strip.
    m_resetLayout->setToolTip(tr("Default widths, both side panels open"));

    connect(m_rename, &QAction::triggered, this, &DocumentLibraryToolbar::renameRequested);
    connect(m_move, &QAction::triggered, this, &DocumentLibraryToolbar::moveRequested);
    connect(m_delete, &QAction::triggered, this, &DocumentLibraryToolbar::deleteRequested);
    connect(m_standardFolders, &QAction::triggered, this,
            &DocumentLibraryToolbar::standardFoldersRequested);
    connect(m_applyStandardFolders, &QAction::triggered, this,
            &DocumentLibraryToolbar::applyStandardFoldersRequested);
    connect(m_resetLayout, &QAction::triggered, this,
            &DocumentLibraryToolbar::resetLayoutRequested);

    connect(m_control.properties, &QAction::triggered, this,
            &DocumentLibraryToolbar::propertiesRequested);
    connect(m_control.recordReview, &QAction::triggered, this,
            &DocumentLibraryToolbar::recordReviewRequested);
    connect(m_control.archive, &QAction::triggered, this,
            &DocumentLibraryToolbar::archiveRequested);
    connect(m_control.unarchive, &QAction::triggered, this,
            &DocumentLibraryToolbar::unarchiveRequested);
    connect(m_control.lists, &QAction::triggered, this,
            &DocumentLibraryToolbar::listsRequested);

    // **triggered, not toggled.** A checkable action fires toggled() when it
    // is set from the remembered value as well, which would save the setting
    // back and reload the tree before anybody had touched it — the same trap
    // the fold buttons hit in step 3c.
    connect(m_control.showArchived, &QAction::triggered, this,
            [this](bool checked) { emit showArchivedToggled(checked); });
}

void DocumentLibraryToolbar::update(const DocumentLibraryNode&    node,
                                    const DocumentLibraryTargets& targets,
                                    bool libraryEditable, bool isOffice,
                                    bool isCompanyLibrary)
{
    // §3: every item says *where* it will create. The place comes from
    // DocumentLibraryTargets, so the item and the write cannot disagree
    // about it.
    const QString where = targets.folderLabel();
    m_newFolder->setText(tr("New folder in %1").arg(where));
    m_newManual->setText(tr("New Manual in %1…").arg(where));
    m_newCollection->setText(tr("New Collection in %1…").arg(where));
    m_newFile->setText(tr("New File document in %1…").arg(where));

    // The section items apply only inside a document that holds children —
    // never on a File document, which is the file itself.
    const bool inADocument = targets.documentHoldsChildren();
    const SpaceKind kind   = targets.documentKind;

    m_childSeparator->setVisible(inADocument);
    m_newChild->setVisible(inADocument);
    if (inADocument) {
        // "New section in 'Deck Manual'" — the document, because that is
        // where it appears, whether it lands beside the selected section or
        // at the top of an empty manual.
        m_newChild->setText(tr("New %1 in '%2'")
                                .arg(DocumentWords::child(kind), targets.documentName));
    }

    // "New subsection under '2.1'" needs something to be under.
    const bool underASection = inADocument && targets.hasSection();
    m_newGrandChild->setVisible(underASection);
    if (underASection) {
        m_newGrandChild->setText(tr("New %1 under '%2'")
                                     .arg(DocumentWords::grandChild(kind),
                                          targets.sectionName));
    }

    // §3: "Greyed with a tooltip where the library is read-only (company
    // library on a vessel)." Greyed rather than hidden, so the reader can
    // see that the action exists and read why it is not available.
    const QString readOnly =
        libraryEditable ? QString()
                        : tr("This library is managed at the office and is read-only here.");
    const QList<QAction*> writes = {m_newFolder, m_newManual,     m_newCollection,
                                    m_newFile,   m_newChild,      m_newGrandChild,
                                    m_rename,    m_move,          m_delete,
                                    m_applyStandardFolders};
    for (QAction* action : writes) {
        action->setEnabled(libraryEditable);
        action->setToolTip(readOnly);
    }

    // Rename, Move and Delete act on the thing itself, so they need one
    // chosen — and a section is the page menu's business, not the library's.
    const bool somethingChosen = node.isFolder() || node.isDocument();
    m_rename->setEnabled(libraryEditable && somethingChosen);
    m_move->setEnabled(libraryEditable && somethingChosen);
    m_delete->setEnabled(libraryEditable && somethingChosen);
    m_move->setText(node.isDocument() ? tr("Move to folder…") : tr("Move to…"));

    // §5 of the library spec, unchanged: editing the structure belongs with
    // the Company library and applying it with a vessel's, and both are the
    // office's only.
    m_standardFolders->setVisible(isOffice && isCompanyLibrary);
    m_applyStandardFolders->setVisible(isOffice && !isCompanyLibrary);

    // The register items (document-control-register-spec.md §3.1, §3.5,
    // §3.6, §4), which decide what to grey from the same two answers.
    m_control.update(targets, libraryEditable, readOnly);
}

QList<QAction*> DocumentLibraryToolbar::newItems() const
{
    return {m_newFolder, m_newManual, m_newCollection, m_newFile, m_newChild, m_newGrandChild};
}

QList<QAction*> DocumentLibraryToolbar::moreItems() const
{
    QList<QAction*> items = {m_rename, m_move, m_delete};
    items.append(m_control.all());
    items.append({m_standardFolders, m_applyStandardFolders, m_resetLayout});
    return items;
}
