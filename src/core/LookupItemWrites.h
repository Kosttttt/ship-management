#pragma once

#include <QString>

class QSqlDatabase;

// The single-row writes of `lookup_item` — insert, rename, retire and soft
// delete (document-control-register-spec.md §4).
//
// Split out of LookupItemRepository, which had reached 343 lines
// (documents-editor-fixes-spec.md §4; CLAUDE.md §9's ~300). The seam is the
// one already there: LookupItemOrder took the two-row swap out of that class
// for the same reason, and what was left was a list of near-identical UPDATE
// statements wrapped in the office-only rule and the "does it need a name?"
// checks. The rules stay in the repository, which is where a caller asks for
// them; the SQL is here.
//
// It holds SQL for `lookup_item` and is used only by that repository, which
// is what §9 allows for a helper in the repository layer. It decides
// nothing: in particular it does **not** ask whether this installation may
// write (§4's office-only rule) or whether an entry is in use — those are
// asked before it is called, so that a write refused for a reason has that
// reason in one place.
class LookupItemWrites
{
public:
    explicit LookupItemWrites(QSqlDatabase& database);

    // One INSERT for both the seed and Add (§4's defaults and the office's
    // own additions differ only in where the position comes from).
    bool insert(const QString& listKey, const QString& name, int position,
                const QString& nodeId, QString* newId = nullptr);

    // The position Add uses: one past the last, retired entries counted, so
    // Add never lands on top of something.
    bool nextPosition(const QString& listKey, int* position);

    // Fixing a spelling, which changes the name everywhere it is shown,
    // including on old revisions (§4).
    bool rename(const QString& itemId, const QString& name);

    // Retire / bring back. Retiring is not deleting: the entry stays on
    // everything that already uses it.
    bool setRetired(const QString& itemId, bool retired);

    // Soft delete, as everything in this project is (CLAUDE.md §6.4): the
    // deletion has to replicate to the other side. Whether the entry *may*
    // be deleted is asked before this is called.
    bool softDelete(const QString& itemId);

    QString errorString() const;

private:
    // The three writes above differ only in their SET clause and in what to
    // say when they fail, so they share one: prepare, bind the audit columns,
    // run, and report an entry that is no longer there.
    bool runUpdate(const QString& setClause, const QList<QVariant>& values,
                   const QString& itemId, const QString& whatFailed);

    QSqlDatabase& m_database;
    QString       m_errorString;
};
