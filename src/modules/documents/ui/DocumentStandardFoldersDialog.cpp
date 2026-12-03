#include "modules/documents/ui/DocumentStandardFoldersDialog.h"

#include "modules/documents/data/DocumentStandardFolders.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHash>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {

constexpr int kIdRole = Qt::UserRole + 1;

} // namespace

DocumentStandardFoldersDialog::DocumentStandardFoldersDialog(DocumentStandardFolders& folders,
                                                             QWidget*                 parent)
    : QDialog(parent)
    , m_folders(folders)
{
    setObjectName(QStringLiteral("standardFoldersDialog"));
    setWindowTitle(tr("Standard vessel folders"));
    setModal(true);
    DocumentWidgetState::rememberSize(this, QStringLiteral("standardFolders"), 0.5);

    auto* explanation = new QLabel(
        tr("Every vessel library starts with these folders. Changing them here changes what "
           "a new vessel gets, and what Apply standard folders adds — it never renames or "
           "removes a folder a ship already has."),
        this);
    explanation->setWordWrap(true);

    m_tree = new QTreeWidget(this);
    m_tree->setObjectName(QStringLiteral("standardFolderTree"));
    m_tree->setHeaderHidden(true);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);

    m_newButton    = new QPushButton(tr("&New folder"), this);
    m_newSubButton = new QPushButton(tr("New &subfolder"), this);
    m_renameButton = new QPushButton(tr("&Rename…"), this);
    m_deleteButton = new QPushButton(tr("&Delete"), this);
    m_newButton->setObjectName(QStringLiteral("newStandardFolderButton"));
    m_newSubButton->setObjectName(QStringLiteral("newStandardSubfolderButton"));
    m_renameButton->setObjectName(QStringLiteral("renameStandardFolderButton"));
    m_deleteButton->setObjectName(QStringLiteral("deleteStandardFolderButton"));

    auto* buttons = new QHBoxLayout;
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->addWidget(m_newButton);
    buttons->addWidget(m_newSubButton);
    buttons->addWidget(m_renameButton);
    buttons->addWidget(m_deleteButton);
    buttons->addStretch();

    auto* closeBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(closeBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(explanation);
    layout->addWidget(m_tree, 1);
    layout->addLayout(buttons);
    layout->addWidget(closeBox);

    connect(m_tree, &QTreeWidget::itemSelectionChanged, this,
            &DocumentStandardFoldersDialog::updateButtons);
    connect(m_newButton, &QPushButton::clicked, this,
            [this] { createFolder(/*asChild=*/false); });
    connect(m_newSubButton, &QPushButton::clicked, this,
            [this] { createFolder(/*asChild=*/true); });
    connect(m_renameButton, &QPushButton::clicked, this,
            &DocumentStandardFoldersDialog::renameFolder);
    connect(m_deleteButton, &QPushButton::clicked, this,
            &DocumentStandardFoldersDialog::deleteFolder);

    reload();
}

void DocumentStandardFoldersDialog::reload()
{
    const QString previous = selectedId();

    if (!m_folders.list(&m_loaded)) {
        QMessageBox::warning(this, tr("Could not read the standard folders"),
                             m_folders.errorString());
        return;
    }

    m_tree->clear();

    // Every item first, then the parenting: the rows come back ordered by
    // position, which is a position among brothers and says nothing about
    // depth, so a child can arrive before its parent.
    QHash<QString, QTreeWidgetItem*> byId;
    QTreeWidgetItem*                 restore = nullptr;
    for (const DocumentStandardFolder& folder : m_loaded) {
        auto* item = new QTreeWidgetItem;
        item->setText(0, folder.name);
        item->setData(0, kIdRole, folder.id);
        byId.insert(folder.id, item);
        if (folder.id == previous) {
            restore = item;
        }
    }
    for (const DocumentStandardFolder& folder : m_loaded) {
        QTreeWidgetItem* item   = byId.value(folder.id);
        QTreeWidgetItem* parent = byId.value(folder.parentId, nullptr);
        if (parent == nullptr) {
            m_tree->addTopLevelItem(item);
        } else {
            parent->addChild(item);
        }
    }

    m_tree->expandAll();
    if (restore != nullptr) {
        m_tree->setCurrentItem(restore);
    }
    updateButtons();
}

QString DocumentStandardFoldersDialog::selectedId() const
{
    QTreeWidgetItem* item = m_tree->currentItem();
    return item == nullptr ? QString() : item->data(0, kIdRole).toString();
}

QString DocumentStandardFoldersDialog::selectedName() const
{
    QTreeWidgetItem* item = m_tree->currentItem();
    return item == nullptr ? QString() : item->text(0);
}

void DocumentStandardFoldersDialog::updateButtons()
{
    const bool onAFolder = !selectedId().isEmpty();
    m_newSubButton->setEnabled(onAFolder);
    m_renameButton->setEnabled(onAFolder);
    m_deleteButton->setEnabled(onAFolder);
}

void DocumentStandardFoldersDialog::createFolder(bool asChild)
{
    bool          accepted = false;
    const QString name     = QInputDialog::getText(this, tr("New standard folder"),
                                                   tr("Folder name:"), QLineEdit::Normal,
                                                   QString(), &accepted);
    if (!accepted || name.trimmed().isEmpty()) {
        return;
    }

    const QString parentId = asChild ? selectedId() : QString();
    if (!m_folders.create(parentId, name.trimmed(), nullptr)) {
        QMessageBox::warning(this, tr("Could not add the folder"), m_folders.errorString());
        return;
    }
    m_changed = true;
    reload();
}

void DocumentStandardFoldersDialog::renameFolder()
{
    const QString id = selectedId();
    if (id.isEmpty()) {
        return;
    }

    bool          accepted = false;
    const QString name = QInputDialog::getText(this, tr("Rename standard folder"),
                                               tr("Folder name:"), QLineEdit::Normal,
                                               selectedName(), &accepted);
    if (!accepted || name.trimmed().isEmpty()) {
        return;
    }

    if (!m_folders.rename(id, name.trimmed())) {
        QMessageBox::warning(this, tr("Could not rename the folder"), m_folders.errorString());
        return;
    }
    m_changed = true;
    reload();
}

void DocumentStandardFoldersDialog::deleteFolder()
{
    const QString id = selectedId();
    if (id.isEmpty()) {
        return;
    }

    // Said plainly, because what it does *not* do is the surprising part: a
    // ship that already has this folder keeps it, with everything in it.
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("Delete the standard folder"),
        tr("Remove '%1' and anything under it from the standard structure?\n\n"
           "Vessel libraries that already have these folders keep them.")
            .arg(selectedName()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }

    if (!m_folders.softDelete(id)) {
        QMessageBox::warning(this, tr("Could not delete the folder"), m_folders.errorString());
        return;
    }
    m_changed = true;
    reload();
}
