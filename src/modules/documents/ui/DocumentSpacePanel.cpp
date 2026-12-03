#include "modules/documents/ui/DocumentSpacePanel.h"

#include "modules/documents/data/DocumentPageRemovals.h"
#include "modules/documents/data/DocumentSpaceRepository.h"

#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QToolButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace {


// Name and kind in one small dialog, because a space's kind cannot be
// changed afterwards — a manual that became a collection would have
// revisions that mean nothing — so it has to be chosen with the name.
bool askForNewSpace(QWidget* parent, QString* name, SpaceKind* kind)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(DocumentSpacePanel::tr("New Space"));
    dialog.setModal(true);

    auto* nameEdit = new QLineEdit(&dialog);
    nameEdit->setObjectName(QStringLiteral("newSpaceNameEdit"));

    auto* kindCombo = new QComboBox(&dialog);
    kindCombo->setObjectName(QStringLiteral("newSpaceKindCombo"));
    kindCombo->addItem(DocumentSpacePanel::tr("Manual — the whole space gets a revision"),
                       static_cast<int>(SpaceKind::Manual));
    kindCombo->addItem(DocumentSpacePanel::tr("Collection — each page is published on its own"),
                       static_cast<int>(SpaceKind::Collection));

    auto* buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QPushButton* okButton = buttons->button(QDialogButtonBox::Ok);
    okButton->setEnabled(false);

    auto* form = new QFormLayout;
    form->addRow(DocumentSpacePanel::tr("&Name:"), nameEdit);
    form->addRow(DocumentSpacePanel::tr("&Kind:"), kindCombo);

    auto* layout = new QVBoxLayout(&dialog);
    layout->addLayout(form);
    layout->addWidget(buttons);

    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(nameEdit, &QLineEdit::textChanged, okButton,
                     [okButton](const QString& text) {
                         okButton->setEnabled(!text.trimmed().isEmpty());
                     });

    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }
    *name = nameEdit->text().trimmed();
    *kind = static_cast<SpaceKind>(kindCombo->currentData().toInt());
    return true;
}

} // namespace

DocumentSpacePanel::DocumentSpacePanel(DocumentSpaceRepository& spaces,
                                       DocumentPageRemovals& removals, QWidget* parent)
    : QWidget(parent)
    , m_spaces(spaces)
    , m_removals(removals)
{
    // documents-layout-spec.md §2.3: one row at the top of the left column —
    // the space as a drop-down, a [+] for a new page, and a [...] menu for
    // the space itself. The list of spaces took a third of the column's
    // height to say something that is one line long.
    m_list = new QComboBox(this);
    m_list->setObjectName(QStringLiteral("documentSpaceSelector"));
    m_list->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_newPageButton = new QToolButton(this);
    m_newPageButton->setObjectName(QStringLiteral("newPageQuickButton"));
    m_newPageButton->setText(QStringLiteral("+"));
    m_newPageButton->setToolTip(tr("New page"));

    m_spaceMenuButton = new QToolButton(this);
    m_spaceMenuButton->setObjectName(QStringLiteral("spaceMenuButton"));
    m_spaceMenuButton->setText(QStringLiteral("⋯"));
    m_spaceMenuButton->setToolTip(tr("This space"));
    m_spaceMenuButton->setPopupMode(QToolButton::InstantPopup);

    auto* menu = new QMenu(m_spaceMenuButton);
    m_newButton    = menu->addAction(tr("New space…"));
    m_renameButton = menu->addAction(tr("Rename…"));
    m_deleteButton = menu->addAction(tr("Delete…"));
    m_newButton->setObjectName(QStringLiteral("newSpaceButton"));
    m_renameButton->setObjectName(QStringLiteral("renameSpaceButton"));
    m_deleteButton->setObjectName(QStringLiteral("deleteSpaceButton"));
    m_spaceMenuButton->setMenu(menu);

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(m_list, 1);
    row->addWidget(m_newPageButton);
    row->addWidget(m_spaceMenuButton);

    connect(m_list, &QComboBox::currentIndexChanged, this, [this](int) {
        updateButtons();
        emit spaceSelected(selectedSpace().id);
    });
    connect(m_newPageButton, &QToolButton::clicked, this,
            &DocumentSpacePanel::newPageRequested);
    connect(m_newButton, &QAction::triggered, this, &DocumentSpacePanel::createSpace);
    connect(m_renameButton, &QAction::triggered, this, &DocumentSpacePanel::renameSpace);
    connect(m_deleteButton, &QAction::triggered, this, &DocumentSpacePanel::deleteSpace);
}

void DocumentSpacePanel::reload()
{
    const QString previous = selectedSpace().id;

    m_loaded.clear();
    if (!m_spaces.list(&m_loaded)) {
        QMessageBox::warning(this, tr("Could not read the spaces"), m_spaces.errorString());
        return;
    }

    // Signals blocked while the rows are rebuilt, or currentRowChanged fires
    // for every intermediate state and the screen reloads a page per row.
    const QSignalBlocker blocker(m_list);
    m_list->clear();

    int restored = -1;
    for (int index = 0; index < m_loaded.size(); ++index) {
        const DocumentSpace& space = m_loaded.at(index);

        m_list->addItem(space.name, space.id);
        // A manual and a collection behave differently when published, so the
        // entry says which is which rather than leaving it to be discovered.
        m_list->setItemData(index,
                            space.isManual()
                                ? tr("Manual — published as a whole revision")
                                : tr("Collection — pages published one at a time"),
                            Qt::ToolTipRole);
        if (space.id == previous) {
            restored = index;
        }
    }

    // By id, so adding or removing a space does not move the selection onto
    // a different one.
    m_list->setCurrentIndex(restored >= 0 ? restored : (m_loaded.isEmpty() ? -1 : 0));

    updateButtons();
    emit spaceSelected(selectedSpace().id);
}

void DocumentSpacePanel::select(const QString& spaceId)
{
    for (int row = 0; row < m_list->count(); ++row) {
        if (m_list->itemData(row).toString() == spaceId) {
            m_list->setCurrentIndex(row);
            return;
        }
    }
}

DocumentSpace DocumentSpacePanel::selectedSpace() const
{
    if (m_list->currentIndex() < 0) {
        return DocumentSpace();
    }
    const QString id = m_list->currentData().toString();
    for (const DocumentSpace& space : m_loaded) {
        if (space.id == id) {
            return space;
        }
    }
    return DocumentSpace();
}

void DocumentSpacePanel::updateButtons()
{
    const DocumentSpace space = selectedSpace();
    const bool          hasOne = !space.id.isEmpty();
    const bool          mayEdit = hasOne && m_spaces.mayEdit(space);

    // §4.3: a vessel installation creates no company spaces, and its own
    // space is made for it — so New Space is the office's button.
    m_newButton->setEnabled(m_spaces.mayEdit(DocumentSpace()));

    m_renameButton->setEnabled(mayEdit);
    // A vessel's own space cannot be deleted: it belongs to the vessel, and
    // an archived vessel's space is hidden rather than removed (§4.3).
    m_deleteButton->setEnabled(mayEdit && !space.isVesselSpace());

    // §2.3: the [+] makes a page, which needs a space to put it in and a
    // space this installation may write to.
    m_newPageButton->setEnabled(mayEdit);
}

void DocumentSpacePanel::createSpace()
{
    QString   name;
    SpaceKind kind = SpaceKind::Unset;
    if (!askForNewSpace(this, &name, &kind)) {
        return;
    }

    if (!m_spaces.createCompanySpace(name, kind, QString(), nullptr)) {
        QMessageBox::warning(this, tr("Could not create the space"), m_spaces.errorString());
        return;
    }
    reload();
}

void DocumentSpacePanel::renameSpace()
{
    const DocumentSpace space = selectedSpace();
    if (space.id.isEmpty()) {
        return;
    }

    bool          accepted = false;
    const QString name     = QInputDialog::getText(this, tr("Rename space"), tr("Name:"),
                                                   QLineEdit::Normal, space.name, &accepted);
    if (!accepted || name.trimmed().isEmpty() || name.trimmed() == space.name) {
        return;
    }

    if (!m_spaces.rename(space.id, name)) {
        QMessageBox::warning(this, tr("Could not rename the space"), m_spaces.errorString());
        return;
    }
    reload();
}

void DocumentSpacePanel::deleteSpace()
{
    const DocumentSpace space = selectedSpace();
    if (space.id.isEmpty()) {
        return;
    }

    int pageCount = 0;
    m_removals.countSpacePages(space.id, &pageCount);

    // §5: an empty space goes without ceremony; one with pages says how many
    // go with it, because "delete space" reads much smaller than it is.
    QMessageBox confirmation(this);
    confirmation.setIcon(QMessageBox::Question);
    confirmation.setWindowTitle(tr("Delete space?"));
    confirmation.setText(tr("Delete '%1'?").arg(space.name));
    confirmation.setInformativeText(
        pageCount == 0
            ? tr("It has no pages.")
            : tr("Its %n page(s) go with it. Nothing is destroyed — a deleted space and its "
                 "pages stay in the database and can be brought back by hand.",
                 nullptr, pageCount));
    confirmation.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    confirmation.setDefaultButton(QMessageBox::No);

    if (confirmation.exec() != QMessageBox::Yes) {
        return;
    }

    // The pages first: a space that vanished with its pages still live would
    // leave them unreachable rather than deleted.
    if (!m_removals.softDeleteSpacePages(space.id)) {
        QMessageBox::warning(this, tr("Could not delete the space"), m_removals.errorString());
        return;
    }
    if (!m_spaces.softDelete(space.id)) {
        QMessageBox::warning(this, tr("Could not delete the space"), m_spaces.errorString());
        return;
    }
    reload();
}
