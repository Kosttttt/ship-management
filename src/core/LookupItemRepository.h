#pragma once

#include "core/LookupItem.h"
#include "core/LookupItemOrder.h"
#include "core/LookupItemWrites.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

class InstallationContext;
class QSqlDatabase;

// Reads and writes `lookup_item` — the editable short lists of
// document-control-register-spec.md §4. The only file holding SQL for that
// table (CLAUDE.md §4 rule 2).
//
// **In core, used by modules.** The vessel type belongs on the vessel record,
// which is core's; the document lists are the documents module's, but one
// generic table serves all three (§7) and a module never reaches into
// another module's tables. So the table and this class are core's, and a
// module asks for its own list by key.
//
// **Office only** (§4). A vessel installation reads the lists and may not
// change them — they arrive by package in step 7 — and that is refused here
// rather than by greying a button, for the same reason the vessel filter is
// in the repository layer (CLAUDE.md §3).
class LookupItemRepository
{
public:
    LookupItemRepository(QSqlDatabase& database, const InstallationContext& installation);

    // One list in its arranged order. `includeRetired` false — the default —
    // is what a drop-down offering a new choice wants; true is what the
    // editor and a register column want, so a retired entry can still be
    // seen and named.
    bool list(const QString& listKey, QList<LookupItem>* items,
              bool includeRetired = false);

    // id → name for one list, for a table that has to label rows it did not
    // read one at a time. Retired entries included: a document that names a
    // retired department still has to show it (§4).
    bool namesFor(const QString& listKey, QHash<QString, QString>* names);

    // The defaults of §4, written into an **empty list only** — the same rule
    // DocumentStandardFolders::ensureSeeded() follows, so that the office's
    // own edits are never overwritten by a later start-up. A list that has
    // ever had a row (retired ones count) is left exactly as it is.
    //
    // Does nothing at all on a vessel installation, which has no business
    // inventing the office's lists.
    bool ensureSeeded(const QString& listKey, const QStringList& defaultNames);

    // Adds at the end of the list. Office only.
    bool add(const QString& listKey, const QString& name, QString* newId = nullptr);

    // Fixing a spelling, which changes the name everywhere it is shown,
    // including on old revisions (§4). It is not for changing what an entry
    // means — that is a new entry and a retired one.
    bool rename(const QString& itemId, const QString& name);

    // Swaps this entry with its neighbour, so the list reads the way the
    // office wants it offered. `up` false moves it down.
    bool move(const QString& itemId, bool up);

    // Retire / bring back. Retiring is not deleting: §4 is explicit that the
    // entry stays on everything that already uses it.
    bool setRetired(const QString& itemId, bool retired);

    // **§9.1 of documents-editor-redesign-spec.md.** Whether anything names
    // this entry — a vessel, a document, a revision or an applies-to row,
    // soft-deleted rows included, because those references stay meaningful
    // for history. Asked of LookupReferences, which is where each owner
    // declares its own columns.
    bool isInUse(const QString& itemId, bool* inUse);

    // Soft-deletes an entry **that nothing refers to**. Refused, with a
    // reason, for one that is in use: that can only be retired.
    bool remove(const QString& itemId);

    QString errorString() const;

private:
    // The one place §4's office-only rule is decided.
    bool mayEdit();

    // One INSERT for both the seed and Add (§4's defaults and the office's
    // own additions differ only in where the position comes from).
    bool insertItem(const QString& listKey, const QString& name, int position,
                    QString* newId = nullptr);

    QSqlDatabase& m_database;
    QString       m_nodeId;
    bool          m_isOffice = false;

    // Moving an entry among its neighbours, which is two writes in one
    // transaction and the one piece of this class that is a thing of its
    // own (CLAUDE.md §9).
    LookupItemOrder m_order;

    // The single-row writes — insert, rename, retire, soft delete
    // (documents-editor-fixes-spec.md §4). The rules above them stay
    // here, where a caller asks for them; the SQL is there.
    LookupItemWrites m_writes;

    QString       m_errorString;
};
