#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

class QSqlDatabase;

// Brings a database up to date by applying the numbered .sql files in a
// migrations folder that have not been applied yet, in numeric order.
//
// CLAUDE.md §6.6: a committed migration is never edited, because installed
// copies have already run it. This class enforces that rule rather than merely
// documenting it — it stores a checksum of every migration it applies and
// refuses to continue if the file has changed since.
//
// The folder is a constructor argument, not a hard-coded path, so the unit
// tests can point it at a temporary directory of their own making.
class MigrationRunner
{
public:
    MigrationRunner(QSqlDatabase& database, const QString& migrationsDirectory);

    // Where the migrations compiled into this executable live. A path inside
    // the binary, not a folder on disk, so an installed copy cannot lose or
    // half-copy them and there is nothing to guess at runtime.
    //
    // Named here rather than spelled out at each call site: main() opens the
    // database with it, and the backup check needs the same answer
    // (database-backup-spec §5.1 check 3).
    static QString compiledInPath();

    // **Where to put a copy of the database before changing its schema**
    // (documents-discoverability-spec.md §7). The data folder, in practice —
    // passed in rather than worked out here, so that nothing in this class
    // guesses a path (CLAUDE.md §10.1) and the tests stay inside a
    // QTemporaryDir.
    //
    // Left unset, no copy is made: that is what an in-memory test database
    // and a fresh install both want. Set, a copy that **fails** stops the
    // migration — see run().
    void setBackupFolder(const QString& folder);

    // Applies whatever is outstanding. Returns false and sets errorString()
    // on the first failure, leaving the failed migration fully rolled back.
    //
    // With a backup folder set, an **existing** database gets a checked copy
    // written before the first migration is applied, and the run stops
    // before touching anything if that copy cannot be made (§7). A database
    // with no migrations recorded yet is brand new: there is nothing in it
    // worth copying, so none is made.
    bool run();

    // The copy written by the last run, for the log entry and for the tests.
    // Empty when none was needed or none was made.
    QString backupWrittenInLastRun() const;

    // The line a migration puts in itself to ask to be run with SQLite's
    // procedure for altering a table that other tables reference
    // (document-library-spec.md §3.1). A marker inside the file rather than a
    // list of file names in this class, so that how a migration is applied is
    // visible to whoever reads the migration.
    //
    // Matched as a whole line, case ignored. It sits inside an SQL comment,
    // so SQLite never sees it.
    static QString tableRebuildMarker();

    // The highest migration number this program carries, for the backup
    // check that refuses a backup made by a newer version
    // (database-backup-spec §5.1 check 3). Reads the migrations folder, not
    // the database, and touches nothing: this is "what do I know how to do",
    // not "what has been done here".
    bool highestAvailableVersion(int* version);

    QString     errorString() const;
    QStringList appliedInLastRun() const;

private:
    struct MigrationFile {
        int     version = 0;
        QString fileName;
        QString filePath;
    };

    bool ensureSchemaVersionTable();

    // §7: the copy before the first migration of this run. `alreadyApplied`
    // is how many migrations this database has recorded — zero means brand
    // new, and a brand-new database needs no copy.
    bool backUpBeforeMigrating(int firstPendingVersion, int alreadyApplied);
    bool discoverMigrations(QList<MigrationFile>* files);
    bool readRecordedChecksums(QHash<int, QString>* checksums);
    bool readMigrationFile(const MigrationFile& file, QString* sql);

    QSqlDatabase& m_database;
    QString       m_migrationsDirectory;
    QString       m_errorString;
    QStringList   m_applied;

    // Empty = no copy is to be made (§7).
    QString m_backupFolder;
    QString m_backupWritten;
};
