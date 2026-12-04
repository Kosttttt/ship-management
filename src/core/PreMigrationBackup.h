#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>

class QSqlDatabase;

// **A checked copy of the database before a migration runs**
// (documents-discoverability-spec.md §7), promised to the developer after
// step 3b's table rebuild — a migration that drops and recreates a table
// other tables reference.
//
// The rule it exists for: if the copy cannot be made, **the migration does
// not run**. A schema change that fails halfway through a table rebuild is
// the one failure this program cannot talk its way out of, and a copy is the
// only thing that makes it survivable. So a copy that fails is not a warning
// to be logged past; it stops the update, and the program says why.
//
// It writes through the existing DatabaseBackup — `VACUUM INTO` plus
// `PRAGMA integrity_check`, the same mechanism the daily backup and the
// manual one use (database-backup-spec §2). Not a file copy: the program
// never guesses where its database is, which is the rule CLAUDE.md §10.1
// exists to enforce.
//
// Every function takes the folder as a parameter and reads no settings of its
// own, exactly as AutomaticBackup does, so the tests run entirely inside a
// QTemporaryDir and nothing can reach the real data folder.
namespace PreMigrationBackup {

// §7: "keep the last 5 of these".
constexpr int kKeepNewest = 5;

// §7's name: ship-management.before-migration-<NNN>-<yyyy-MM-dd_HHmmss>.db
//
// <NNN> is the migration about to be applied — the first outstanding one —
// so the file says what the database was like *before* that number ran.
QString fileNameFor(int migrationVersion, const QDateTime& when);

// Whether a name is one of ours. The only thing pruning is ever allowed to
// delete: never a daily backup, never a manual one, never anything else
// somebody keeps in the data folder (§7: "never touch other files").
bool isPreMigrationFileName(const QString& fileName);

// Deletes ours beyond the newest `keep`, oldest first, and returns how many
// went. Oldest decided by the timestamp in the name, which sorts
// lexicographically because it is written yyyy-MM-dd_HHmmss.
int prune(const QString& folder, int keep, QStringList* removed = nullptr);

// Writes the copy. Returns false and fills `errorString` when it could not
// be made — and the caller must then **not** migrate.
//
// `savedPath` is filled in on success, for the log entry §7 asks for.
bool write(QSqlDatabase& connection, const QString& folder, int migrationVersion,
           const QDateTime& when, QString* savedPath, QString* errorString);

} // namespace PreMigrationBackup
