#include "widgets/LookupListEditor.h"

#include "core/LookupItemRepository.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPalette>
#include <QPushButton>
#include <QVBoxLayout>

LookupListEditor::LookupListEditor(LookupItemRepository& lookups, const QString& listKey,
                                   const QString& singular, bool editable, QWidget* parent)
    : QWidget(parent)
    , m_lookups(lookups)
    , m_listKey(listKey)
    , m_singular(singular)
    , m_editable(editable)
{
    m_list = new QListWidget(this);
    // So a test can find the right one when two editors sit side by side.
    m_list->setObjectName(listKey + QStringLiteral("ListWidget"));

    m_add    = makeButton(tr("Add…"), listKey + QStringLiteral("AddButton"));
    m_rename = makeButton(tr("Rename…"), listKey + QStringLiteral("RenameButton"));
    m_up     = makeButton(tr("Up"), listKey + QStringLiteral("UpButton"));
    m_down   = makeButton(tr("Down"), listKey + QStringLiteral("DownButton"));
    m_retire = makeButton(tr("Retire"), listKey + QStringLiteral("RetireButton"));
 
    // documents-editor-redesign-spec.md §9.1: Delete, for an entry nothing
    // refers to. Below Retire, because retiring is the usual answer and
    // deleting is for the one that was typed by mistake.
    m_delete = makeButton(tr("Delete"), listKey + QStringLiteral("DeleteButton"));

    auto* buttons = new QVBoxLayout;
    buttons->addWidget(m_add);
    buttons->addWidget(m_rename);
    buttons->addWidget(m_up);
    buttons->addWidget(m_down);
    buttons->addWidget(m_retire);
    buttons->addWidget(m_delete);
    buttons->addStretch(1);

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(m_list, 1);
    row->addLayout(buttons);

    connect(m_add, &QPushButton::clicked, this, [this] { add(); });
    connect(m_rename, &QPushButton::clicked, this, [this] { rename(); });
    connect(m_up, &QPushButton::clicked, this, [this] { move(true); });
    connect(m_down, &QPushButton::clicked, this, [this] { move(false); });
    connect(m_retire, &QPushButton::clicked, this, [this] { toggleRetired(); });
    connect(m_delete, &QPushButton::clicked, this, [this] { removeEntry(); });
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int) { updateButtons(); });

    reload();
}

void LookupListEditor::reload()
{
    const QString wasSelected = selectedId();

    m_items.clear();
    // Retired entries **included**: §4 says a retired entry stays visible to
    // whoever edits the list — it is no longer offered for a new choice,
    // which is a different thing from being gone.
    if (!m_lookups.list(m_listKey, &m_items, /*includeRetired=*/true)) {
        QMessageBox::warning(this, tr("Could not read the list"), m_lookups.errorString());
    }

    m_list->clear();
    for (const LookupItem& item : m_items) {
        auto* row = new QListWidgetItem(
            item.isRetired ? tr("%1  (retired)").arg(item.name) : item.name, m_list);
        row->setData(Qt::UserRole, item.id);
        if (item.isRetired) {
            // Greyed, so a list somebody is looking down reads as what is on
            // offer and what is only still named by old records.
            row->setForeground(palette().brush(QPalette::Disabled, QPalette::Text));
        }
        if (item.id == wasSelected) {
            m_list->setCurrentItem(row);
        }
    }
    updateButtons();
}

QPushButton* LookupListEditor::makeButton(const QString& text, const QString& name)
{
    auto* button = new QPushButton(text, this);
    button->setObjectName(name);
    return button;
}

QString LookupListEditor::selectedId() const
{
    QListWidgetItem* row = m_list->currentItem();
    return row == nullptr ? QString() : row->data(Qt::UserRole).toString();
}

const LookupItem* LookupListEditor::selectedItem() const
{
    const QString id = selectedId();
    for (const LookupItem& item : m_items) {
        if (item.id == id) {
            return &item;
        }
    }
    return nullptr;
}

void LookupListEditor::updateButtons()
{
    const LookupItem* chosen = selectedItem();
    m_add->setEnabled(m_editable);
    m_rename->setEnabled(m_editable && chosen != nullptr);
    m_up->setEnabled(m_editable && chosen != nullptr);
    m_down->setEnabled(m_editable && chosen != nullptr);
    m_retire->setEnabled(m_editable && chosen != nullptr);

    // §9.1: "Anything in use can still only be retired; the button explains
    // why when greyed." The question is one query per declared column, and
    // it is asked on every change of selection rather than cached: a
    // document published in another window between two clicks would make a
    // cached answer wrong in the one direction that loses data.
    bool inUse = true;
    if (chosen != nullptr && !m_lookups.isInUse(chosen->id, &inUse)) {
        inUse = true; // Could not tell: never offer Delete on a guess.
    }
    m_delete->setEnabled(m_editable && chosen != nullptr && !inUse);
    m_delete->setToolTip(
        chosen == nullptr
            ? tr("Choose an entry.")
            : (inUse ? tr("This %1 is in use — a vessel, document or revision names it."
                          " Retire it instead.")
                           .arg(m_singular)
                     : tr("Delete this %1. Nothing refers to it.").arg(m_singular)));
    if (chosen != nullptr) {
        // The same button both ways: retiring is reversible, and §4 calls the
        // way back "bring back" rather than "un-retire".
        m_retire->setText(chosen->isRetired ? tr("Bring back") : tr("Retire"));
    }
}

bool LookupListEditor::askName(const QString& title, const QString& current, QString* name)
{
    bool          accepted = false;
    const QString answer =
        QInputDialog::getText(this, title, tr("Name:"), QLineEdit::Normal, current, &accepted)
            .trimmed();
    if (!accepted || answer.isEmpty()) {
        return false;
    }
    *name = answer;
    return true;
}

void LookupListEditor::report()
{
    QMessageBox::warning(this, tr("Could not change the list"), m_lookups.errorString());
}

void LookupListEditor::add()
{
    QString name;
    if (!askName(tr("Add a %1").arg(m_singular), QString(), &name)) {
        return;
    }
    if (!m_lookups.add(m_listKey, name)) {
        report();
    }
    reload();
}

void LookupListEditor::rename()
{
    const LookupItem* chosen = selectedItem();
    if (chosen == nullptr) {
        return;
    }
    QString name;
    if (!askName(tr("Rename the %1").arg(m_singular), chosen->name, &name)) {
        return;
    }
    // §4: renaming changes the name everywhere it is shown, old revisions
    // included, because it is for fixing a spelling. Said out loud here,
    // once, rather than left for somebody to find out.
    if (QMessageBox::question(
            this, tr("Rename the %1").arg(m_singular),
            tr("'%1' will read '%2' everywhere it is shown, including on revisions "
               "already published.\n\nTo change what an entry means, add a new one and "
               "retire this one instead.")
                .arg(chosen->name, name))
        != QMessageBox::Yes) {
        return;
    }
    if (!m_lookups.rename(chosen->id, name)) {
        report();
    }
    reload();
}

void LookupListEditor::move(bool up)
{
    const QString id = selectedId();
    if (id.isEmpty()) {
        return;
    }
    if (!m_lookups.move(id, up)) {
        report();
    }
    reload();
}

void LookupListEditor::toggleRetired()
{
    const LookupItem* chosen = selectedItem();
    if (chosen == nullptr) {
        return;
    }
    if (!chosen->isRetired
        && QMessageBox::question(
               this, tr("Retire '%1'?").arg(chosen->name),
               tr("It will no longer be offered for a new choice. Everything that already "
                  "names it keeps it, and you can bring it back at any time."))
               != QMessageBox::Yes) {
        return;
    }
    if (!m_lookups.setRetired(chosen->id, !chosen->isRetired)) {
        report();
    }
    reload();
}

void LookupListEditor::removeEntry()
{
    const LookupItem* chosen = selectedItem();
    if (chosen == nullptr) {
        return;
    }

    // Named in the question, because a list of short words is easy to
    // mis-click and the row is about to go.
    if (QMessageBox::question(this, tr("Delete this %1?").arg(m_singular),
                              tr("Delete “%1”? Nothing refers to it, so nothing on screen"
                                 " will change.")
                                  .arg(chosen->name))
        != QMessageBox::Yes) {
        return;
    }

    if (!m_lookups.remove(chosen->id)) {
        report();
        return;
    }
    reload();
}
