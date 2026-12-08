#pragma once

#include "core/LookupItem.h"

#include <QList>
#include <QString>
#include <QWidget>

class LookupItemRepository;
class QListWidget;
class QPushButton;

// One editable short list, with Add, Rename, Up, Down, Retire and Delete
// (document-control-register-spec.md §4). Vessel types in Settings, owner
// departments and change types in Documents.
//
// **In `src/widgets/` because two layers share it**
// (step4-followups-spec.md §1). §4 of the register spec puts the three lists
// in two different places on purpose — vessel types in the shell's Settings
// because the vessel record is core's, the two document lists inside
// Documents because adding to a module must not mean changing the shell
// (CLAUDE.md §7). Both need exactly the same five buttons.
//
// Step 4 first solved that by making this a header-only widget in `core/`,
// since ShipCore was the only library both the shell and the module linked.
// It worked, and it broke "core has no screens" (CLAUDE.md §4): core links
// Qt6::Core and Qt6::Sql and must stay usable without a window. `ShipWidgets`
// is the honest answer — a UI-layer library of shared pieces, linking ShipCore
// and Qt6::Widgets, which both the shell and any module may link. A module
// still never includes another **module's** headers; this folder is shared
// ground, like `core/`.
//
// No business rules and no SQL here (§1): every decision this widget makes is
// about buttons, and every write goes to LookupItemRepository.
class LookupListEditor : public QWidget
{
    Q_OBJECT

public:
    // `listKey` is one of LookupList's three. `singular` names one entry for
    // the dialogs — "vessel type", "department" — because "Add" and "Rename"
    // ask about a thing and should say which.
    LookupListEditor(LookupItemRepository& lookups, const QString& listKey,
                     const QString& singular, bool editable, QWidget* parent = nullptr);

    // The entries as the editor last read them, retired ones included — what
    // a test asks instead of reading the rows out of the widget.
    QList<LookupItem> entries() const { return m_items; }

    void reload();

private:
    QPushButton* makeButton(const QString& text, const QString& name);

    QString           selectedId() const;
    const LookupItem* selectedItem() const;

    void updateButtons();

    // One place for "ask for a name, refuse an empty one".
    bool askName(const QString& title, const QString& current, QString* name);

    void report();

    void add();
    void rename();
    void move(bool up);
    void toggleRetired();

    // §9.1, and only ever reachable when the button is enabled.
    void removeEntry();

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
    QPushButton* m_delete = nullptr;

    QList<LookupItem> m_items;
};
