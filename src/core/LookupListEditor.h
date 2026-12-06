#pragma once

#include "core/LookupItem.h"
#include "core/LookupItemRepository.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>

// One editable short list, with Add, Rename, Up, Down and Retire
// (document-control-register-spec.md §4). Vessel types in Settings, owner
// departments and change types in Documents.
//
// **Header-only, and with no Q_OBJECT.** §4 puts the three lists in two
// different places on purpose — vessel types in the shell's Settings because
// the vessel record is core's, the two document lists inside Documents
// because adding to a module must not mean changing the shell (CLAUDE.md §7).
// Both need exactly the same five buttons, and the two layers cannot share a
// compiled widget: `ShipCore` is the only library both link, and it links
// Qt6::Core and Qt6::Sql rather than Qt6::Widgets. So this is a header, each
// UI layer compiles its own copy of it, and there is still only one
// implementation of "retire does not delete" to get wrong.
//
// It has no signals, which is what lets it do without Q_OBJECT and moc: every
// button is wired to a lambda over its own children, and a list that changed
// is re-read from the repository rather than announced.
class LookupListEditor : public QWidget
{
public:
    // `listKey` is one of LookupList's three. `singular` names one entry for
    // the dialogs — "vessel type", "department" — because "Add" and "Rename"
    // ask about a thing and should say which.
    LookupListEditor(LookupItemRepository& lookups, const QString& listKey,
                     const QString& singular, bool editable, QWidget* parent = nullptr)
        : QWidget(parent)
        , m_lookups(lookups)
        , m_listKey(listKey)
        , m_singular(singular)
        , m_editable(editable)
    {
        m_list = new QListWidget(this);
        // So a test can find the right one when two editors sit side by side.
        m_list->setObjectName(listKey + QStringLiteral("ListWidget"));

        m_add     = makeButton(tr("Add…"), listKey + QStringLiteral("AddButton"));
        m_rename  = makeButton(tr("Rename…"), listKey + QStringLiteral("RenameButton"));
        m_up      = makeButton(tr("Up"), listKey + QStringLiteral("UpButton"));
        m_down    = makeButton(tr("Down"), listKey + QStringLiteral("DownButton"));
        m_retire  = makeButton(tr("Retire"), listKey + QStringLiteral("RetireButton"));

        auto* buttons = new QVBoxLayout;
        buttons->addWidget(m_add);
        buttons->addWidget(m_rename);
        buttons->addWidget(m_up);
        buttons->addWidget(m_down);
        buttons->addWidget(m_retire);
        buttons->addStretch(1);

        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(0, 0, 0, 0);
        row->addWidget(m_list, 1);
        row->addLayout(buttons);

        QObject::connect(m_add, &QPushButton::clicked, this, [this] { add(); });
        QObject::connect(m_rename, &QPushButton::clicked, this, [this] { rename(); });
        QObject::connect(m_up, &QPushButton::clicked, this, [this] { move(true); });
        QObject::connect(m_down, &QPushButton::clicked, this, [this] { move(false); });
        QObject::connect(m_retire, &QPushButton::clicked, this, [this] { toggleRetired(); });
        QObject::connect(m_list, &QListWidget::currentRowChanged, this,
                         [this](int) { updateButtons(); });

        reload();
    }

    // The entries as the editor last read them, retired ones included — what
    // a test asks instead of reading the rows out of the widget.
    QList<LookupItem> entries() const { return m_items; }

    void reload()
    {
        const QString wasSelected = selectedId();

        m_items.clear();
        // Retired entries **included**: §4 says a retired entry stays
        // visible to whoever edits the list — it is no longer offered for a
        // new choice, which is a different thing from being gone.
        if (!m_lookups.list(m_listKey, &m_items, /*includeRetired=*/true)) {
            QMessageBox::warning(this, tr("Could not read the list"), m_lookups.errorString());
        }

        m_list->clear();
        for (const LookupItem& item : m_items) {
            auto* row = new QListWidgetItem(
                item.isRetired ? tr("%1  (retired)").arg(item.name) : item.name, m_list);
            row->setData(Qt::UserRole, item.id);
            if (item.isRetired) {
                // Greyed, so a list somebody is looking down reads as what is
                // on offer and what is only still named by old records.
                row->setForeground(palette().brush(QPalette::Disabled, QPalette::Text));
            }
            if (item.id == wasSelected) {
                m_list->setCurrentItem(row);
            }
        }
        updateButtons();
    }

private:
    QPushButton* makeButton(const QString& text, const QString& name)
    {
        auto* button = new QPushButton(text, this);
        button->setObjectName(name);
        return button;
    }

    QString selectedId() const
    {
        QListWidgetItem* row = m_list->currentItem();
        return row == nullptr ? QString() : row->data(Qt::UserRole).toString();
    }

    const LookupItem* selectedItem() const
    {
        const QString id = selectedId();
        for (const LookupItem& item : m_items) {
            if (item.id == id) {
                return &item;
            }
        }
        return nullptr;
    }

    void updateButtons()
    {
        const LookupItem* chosen = selectedItem();
        m_add->setEnabled(m_editable);
        m_rename->setEnabled(m_editable && chosen != nullptr);
        m_up->setEnabled(m_editable && chosen != nullptr);
        m_down->setEnabled(m_editable && chosen != nullptr);
        m_retire->setEnabled(m_editable && chosen != nullptr);
        if (chosen != nullptr) {
            // The same button both ways: retiring is reversible, and §4 calls
            // the way back "bring back" rather than "un-retire".
            m_retire->setText(chosen->isRetired ? tr("Bring back") : tr("Retire"));
        }
    }

    // One place for "ask for a name, refuse an empty one".
    bool askName(const QString& title, const QString& current, QString* name)
    {
        bool accepted = false;
        const QString answer =
            QInputDialog::getText(this, title, tr("Name:"), QLineEdit::Normal, current,
                                  &accepted)
                .trimmed();
        if (!accepted || answer.isEmpty()) {
            return false;
        }
        *name = answer;
        return true;
    }

    void report()
    {
        QMessageBox::warning(this, tr("Could not change the list"), m_lookups.errorString());
    }

    void add()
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

    void rename()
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

    void move(bool up)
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

    void toggleRetired()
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

    LookupItemRepository& m_lookups;
    QString               m_listKey;
    QString               m_singular;
    bool                  m_editable = false;

    QListWidget* m_list   = nullptr;
    QPushButton* m_add    = nullptr;
    QPushButton* m_rename = nullptr;
    QPushButton* m_up     = nullptr;
    QPushButton* m_down   = nullptr;
    QPushButton* m_retire = nullptr;

    QList<LookupItem> m_items;
};
