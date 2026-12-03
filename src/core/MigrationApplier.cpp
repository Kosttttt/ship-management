#include "core/MigrationApplier.h"

#include "core/MigrationRunner.h"
#include "core/SqlStatementSplitter.h"

#include <QDateTime>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QUuid>

namespace {

// document-library-spec.md §3.1: a migration says for itself that it needs
// the foreign-key procedure, by putting the marker on a line of its own
// inside a comment. Unmissable to anyone reading the migration, and invisible
// to SQLite, which never sees comments — SqlStatementSplitter drops them.
//
// Neither case nor surrounding whitespace is worth being strict about.
// Anything else on the line is: a sentence that merely mentions the marker
// must not change how a migration runs.
bool asksForTableRebuild(const QString& sql)
{
    const QStringList lines = sql.split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        if (line.trimmed().compare(MigrationRunner::tableRebuildMarker(), Qt::CaseInsensitive)
            == 0) {
            return true;
        }
    }
    return false;
}

} // namespace

MigrationApplier::MigrationApplier(QSqlDatabase& database)
    : m_database(database)
{
}

bool MigrationApplier::apply(const Target& target)
{
    m_errorString.clear();

    // The file chooses; nothing here keeps a list of names, so a migration
    // added in five years' time needs no change to this class.
    return asksForTableRebuild(target.sql) ? applyTableRebuild(target)
                                           : applyInOneTransaction(target);
}

bool MigrationApplier::applyInOneTransaction(const Target& target)
{
    // One transaction per migration. If number 5 fails, migrations 1 to 4 stay
    // applied and recorded; only the broken one is undone. SQLite rolls back
    // CREATE TABLE as readily as INSERT, so a half-built schema is impossible.
    if (!m_database.transaction()) {
        m_errorString = QStringLiteral("Could not start a transaction for migration %1:\n%2")
                            .arg(target.fileName, m_database.lastError().text());
        return false;
    }

    if (!runStatements(target) || !recordMigration(target)) {
        m_database.rollback();
        return false;
    }

    if (!m_database.commit()) {
        m_errorString = QStringLiteral("Could not commit migration %1:\n%2")
                            .arg(target.fileName, m_database.lastError().text());
        m_database.rollback();
        return false;
    }

    return true;
}

bool MigrationApplier::applyTableRebuild(const Target& target)
{
    // Step 1, and the reason this mode has to exist at all: PRAGMA
    // foreign_keys is **ignored inside a transaction**, so a migration file
    // cannot ask for it itself — by the time its first statement runs, a
    // transaction is already open.
    //
    // With foreign keys off, DROP TABLE on a referenced table is allowed, and
    // the rows that pointed at it are left alone rather than refused or
    // cascaded away. ALTER TABLE ... RENAME TO then puts the rebuilt table
    // under the old name and those references are sound again — which is
    // exactly what foreign_key_check exists to confirm.
    if (!setForeignKeys(false)) {
        return false;
    }

    // Every exit from here puts the connection back as it was found. Leaving
    // foreign keys off would silently disable them for the rest of the
    // program's run — a worse outcome than the failed migration that caused
    // it, and a far quieter one.
    const auto finish = [this](bool result) {
        const QString earlier = m_errorString;
        if (!setForeignKeys(true)) {
            // The rebuild's own reason is the useful half; keep it in front.
            if (!earlier.isEmpty()) {
                m_errorString = earlier + QStringLiteral("\n\n") + m_errorString;
            }
            return false;
        }
        return result;
    };

    if (!m_database.transaction()) {
        m_errorString = QStringLiteral("Could not start a transaction for migration %1:\n%2")
                            .arg(target.fileName, m_database.lastError().text());
        return finish(false);
    }

    if (!runStatements(target)) {
        m_database.rollback();
        return finish(false);
    }

    // Step 2: the rebuild is done but not committed. Every foreign key in the
    // database is checked, not only the rebuilt table's, because a mistake in
    // the copy — a row left behind, a column missed — shows up as a child row
    // pointing at a parent that is no longer there, and this is the last
    // moment at which it can still be undone.
    if (!foreignKeysAreIntact(target) || !recordMigration(target)) {
        m_database.rollback();
        return finish(false);
    }

    if (!m_database.commit()) {
        m_errorString = QStringLiteral("Could not commit migration %1:\n%2")
                            .arg(target.fileName, m_database.lastError().text());
        m_database.rollback();
        return finish(false);
    }

    return finish(true);
}

bool MigrationApplier::runStatements(const Target& target)
{
    const QStringList statements = SqlStatementSplitter::split(target.sql);
    for (const QString& statement : statements) {
        QSqlQuery query(m_database);
        if (!query.exec(statement)) {
            m_errorString = QStringLiteral("Migration %1 failed and was rolled back.\n\n"
                                           "Statement:\n%2\n\nThe database reported:\n%3")
                                .arg(target.fileName, statement, query.lastError().text());
            return false;
        }
    }
    return true;
}

bool MigrationApplier::foreignKeysAreIntact(const Target& target)
{
    QSqlQuery check(m_database);
    if (!check.exec(QStringLiteral("PRAGMA foreign_key_check"))) {
        m_errorString = QStringLiteral("Migration %1 could not be checked for broken references, "
                                       "so it was rolled back:\n%2")
                            .arg(target.fileName, check.lastError().text());
        return false;
    }

    // No rows means nothing is broken, which is the whole of what §3.1 asks
    // for before the commit.
    if (!check.next()) {
        return true;
    }

    // Each row is one child row whose parent is missing: the child table, its
    // rowid, the parent table, and which foreign key it was. The first is
    // named in the message, because somebody reading it needs a place to
    // start rather than a count.
    m_errorString =
        QStringLiteral("Migration %1 left broken references behind, so it was rolled back.\n\n"
                       "The first one SQLite found: a row in %2 points at a row in %3 that is "
                       "not there.")
            .arg(target.fileName, check.value(0).toString(), check.value(2).toString());
    return false;
}

bool MigrationApplier::setForeignKeys(bool on)
{
    QSqlQuery     pragma(m_database);
    const QString statement = on ? QStringLiteral("PRAGMA foreign_keys = ON")
                                 : QStringLiteral("PRAGMA foreign_keys = OFF");

    if (!pragma.exec(statement)) {
        m_errorString = QStringLiteral("Could not turn foreign keys %1 for a table rebuild:\n%2")
                            .arg(on ? QStringLiteral("back on") : QStringLiteral("off"),
                                 pragma.lastError().text());
        return false;
    }
    return true;
}

bool MigrationApplier::recordMigration(const Target& target)
{
    const QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    const QString id  = QUuid::createUuid().toString(QUuid::WithoutBraces);

    QSqlQuery insert(m_database);
    insert.prepare(QStringLiteral(
        "INSERT INTO schema_version"
        " (id, version, file_name, checksum, created_at, created_by,"
        "  updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES (?, ?, ?, ?, ?, 'SYSTEM', ?, 'SYSTEM', 0, 'LOCAL', 1)"));
    insert.addBindValue(id);
    insert.addBindValue(target.version);
    insert.addBindValue(target.fileName);
    insert.addBindValue(target.checksum);
    insert.addBindValue(now);
    insert.addBindValue(now);

    if (!insert.exec()) {
        m_errorString = QStringLiteral("Could not record migration %1 in schema_version:\n%2")
                            .arg(target.fileName, insert.lastError().text());
        return false;
    }
    return true;
}

QString MigrationApplier::errorString() const
{
    return m_errorString;
}
