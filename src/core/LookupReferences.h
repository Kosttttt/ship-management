#pragma once

#include <QList>
#include <QString>

class QSqlDatabase;

// **What refers to an entry of an editable list**
// (documents-editor-redesign-spec.md §9.1).
//
// §9.1 offers Delete for a vessel type, department or change type only when
// nothing refers to it. Something has to know where those references are, and
// the places are spread across layers: `vessel.vessel_type_id` is core's,
// while the owner department, the two change types and the applies-to rows
// belong to the documents module (CLAUDE.md §5).
//
// So nobody is told: **each owner declares its own columns**. Core declares
// the one on `vessel` in this class's constructor, because that is core's own
// table. The documents module declares its four when it is constructed. No
// layer reads another's schema, and adding a module with a list of its own
// means adding a `declare()` call beside its migrations rather than editing
// this file.
//
// **Why one shared instance.** The question "is this entry in use" is asked
// by one shared widget (`LookupListEditor`) in two different places — the
// shell's Settings and a dialog inside Documents — and the answer depends on
// modules neither of them may include. A single registry each owner adds to
// is the one arrangement where both askers get the whole answer. It is a
// singleton with a stated reason, not a convenience (CLAUDE.md §10:
// "no design pattern without a stated reason").
//
// **Soft-deleted rows count.** A revision that was withdrawn still names the
// change type it was published under, and a deleted vessel still has a type
// in its history. Deleting the entry those rows point at would leave the
// audit trail naming nothing, which is why the queries here do not filter on
// `is_deleted` — the one place in this project that deliberately does not.
class LookupReferences
{
public:
    struct Column {
        QString table;
        QString column;
    };

    // The one registry. Core's own column is declared by the constructor.
    static LookupReferences& shared();

    // Adds a column that holds `lookup_item.id` values. Declaring the same
    // column twice is harmless — a module constructed once per run, and a
    // test that builds two of them, both arrive here.
    void declare(const QString& table, const QString& column);

    const QList<Column>& declared() const { return m_columns; }

    // Whether any row anywhere names this entry. False with no error when
    // nothing does; false with an error set when a query failed, which a
    // caller must read as "do not offer Delete" rather than as "unused".
    bool isInUse(QSqlDatabase& database, const QString& itemId, bool* inUse);

    QString errorString() const { return m_errorString; }

private:
    LookupReferences();

    QList<Column> m_columns;
    QString       m_errorString;
};
