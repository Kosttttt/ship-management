#pragma once

#include <QString>

class QSqlDatabase;

// Applies one migration file to the database and records that it ran.
//
// Split out of MigrationRunner, which had reached CLAUDE.md §9's ~300 lines
// before the table-rebuild mode of document-library-spec.md §3.1 was added.
// The seam is a real one rather than a line count: MigrationRunner answers
// "which migrations are there, which have already run, and has any of them
// been edited since"; this class answers "run this one". Same layer (core),
// used only by MigrationRunner.
class MigrationApplier
{
public:
    explicit MigrationApplier(QSqlDatabase& database);

    // Everything one migration needs. Passed as a group rather than as four
    // arguments threaded through five private methods, and rather than kept
    // as members — this object is reused for every migration in a run, and a
    // half-set member from the previous one is the kind of mistake that
    // writes the wrong row into schema_version.
    struct Target {
        int     version = 0;
        QString fileName;
        QString sql;
        QString checksum;
    };

    // Runs the whole file and writes its schema_version row, inside one
    // transaction either way: a migration that half ran is not something a
    // database recovers from.
    //
    // A file that marks itself with MigrationRunner::tableRebuildMarker()
    // gets SQLite's documented procedure for altering a table that other
    // tables reference; everything else gets the plain path, which is what
    // the first fifteen migrations want.
    //
    // On failure nothing of the migration remains, and errorString() says
    // what happened in words a developer can act on.
    bool apply(const Target& target);

    QString errorString() const;

private:
    bool applyInOneTransaction(const Target& target);

    // SQLite's procedure (§3.1): foreign keys off **before** the
    // transaction, because PRAGMA foreign_keys is a no-op inside one; the
    // rebuild; PRAGMA foreign_key_check, which must return no rows, before
    // the commit; foreign keys back on.
    bool applyTableRebuild(const Target& target);

    // The file's statements, inside whatever transaction the caller has
    // already begun. Shared by both paths so they cannot drift apart in how
    // they report a failing statement.
    bool runStatements(const Target& target);

    bool recordMigration(const Target& target);

    // Fails, naming the first offender, if PRAGMA foreign_key_check reports
    // any child row whose parent is missing.
    bool foreignKeysAreIntact(const Target& target);

    bool setForeignKeys(bool on);

    QSqlDatabase& m_database;
    QString       m_errorString;
};
