#include "core/MigrationRunner.h"

#include "core/MigrationApplier.h"
#include "core/PreMigrationBackup.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTextStream>

#include <algorithm>

namespace {

// Line endings differ between a Windows checkout and a Linux one. Hashing the
// raw bytes would report an unmodified migration as tampered with the first
// time the repository is cloned on another platform.
QString checksumOf(const QString& sql)
{
    QString normalised = sql;
    normalised.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    const QByteArray digest =
        QCryptographicHash::hash(normalised.toUtf8(), QCryptographicHash::Sha256);
    return QString::fromLatin1(digest.toHex());
}

} // namespace

MigrationRunner::MigrationRunner(QSqlDatabase& database, const QString& migrationsDirectory)
    : m_database(database)
    , m_migrationsDirectory(migrationsDirectory)
{
}

bool MigrationRunner::run()
{
    m_errorString.clear();
    m_applied.clear();
    m_backupWritten.clear();

    if (!m_database.isOpen()) {
        m_errorString = QStringLiteral("The database is not open, so migrations cannot run.");
        return false;
    }

    if (!ensureSchemaVersionTable()) {
        return false;
    }

    QList<MigrationFile> files;
    if (!discoverMigrations(&files)) {
        return false;
    }

    QHash<int, QString> recorded;
    if (!readRecordedChecksums(&recorded)) {
        return false;
    }

    // §7: one copy for the whole run, before the first migration touches
    // anything — not one per migration. The number on it is the first
    // outstanding one, so the file says what the database was like before
    // that number ran.
    const int alreadyApplied = recorded.size();
    bool      backedUp       = false;

    for (const MigrationFile& file : files) {
        QString sql;
        if (!readMigrationFile(file, &sql)) {
            return false;
        }

        const QString checksum = checksumOf(sql);
        const auto    existing = recorded.constFind(file.version);

        if (existing == recorded.constEnd() && !backedUp) {
            if (!backUpBeforeMigrating(file.version, alreadyApplied)) {
                return false; // nothing has been applied, and nothing will be
            }
            backedUp = true;
        }

        if (existing != recorded.constEnd()) {
            if (*existing != checksum) {
                m_errorString =
                    QStringLiteral("Migration %1 has been changed since it was applied to this "
                                   "database.\n\nA migration that has already run must never be "
                                   "edited; add a new numbered migration instead.")
                        .arg(file.fileName);
                return false;
            }
            continue;
        }

        // How the file is run — plain, or SQLite's table-rebuild procedure —
        // is the file's own choice, and MigrationApplier reads it from the
        // file (document-library-spec.md §3.1).
        MigrationApplier applier(m_database);
        if (!applier.apply({file.version, file.fileName, sql, checksum})) {
            m_errorString = applier.errorString();
            return false;
        }
        m_applied.append(file.fileName);
    }

    return true;
}

void MigrationRunner::setBackupFolder(const QString& folder)
{
    m_backupFolder = folder;
}

QString MigrationRunner::backupWrittenInLastRun() const
{
    return m_backupWritten;
}

bool MigrationRunner::backUpBeforeMigrating(int firstPendingVersion, int alreadyApplied)
{
    if (m_backupFolder.isEmpty()) {
        return true; // no folder configured, so §7 does not apply
    }

    // §7: "A brand-new empty database needs no copy." Nothing recorded in
    // schema_version means this database has never had a migration applied,
    // so there is nothing in it anybody could want back.
    if (alreadyApplied == 0) {
        return true;
    }

    QString error;
    if (!PreMigrationBackup::write(m_database, m_backupFolder, firstPendingVersion,
                                   QDateTime::currentDateTimeUtc(), &m_backupWritten, &error)) {
        // §7: "If that copy fails, **don't migrate** — stop with a clear
        // message (the program can't safely continue)." A schema change that
        // fails halfway through a table rebuild is the one failure this
        // program cannot talk its way out of.
        m_errorString =
            QStringLiteral(
                "The database could not be backed up before updating it, so the update was "
                "not started.\n\n%1\n\nYour data has not been changed. Make the backup folder "
                "available and start the program again.")
                .arg(error);
        qCritical() << "Pre-migration backup failed, so migrations were not applied:" << error;
        return false;
    }

    qInfo() << "Database copied before migration" << firstPendingVersion << "to"
            << m_backupWritten;
    return true;
}

bool MigrationRunner::ensureSchemaVersionTable()
{
    // Created here rather than in a migration, because the runner has to read
    // this table to discover which migrations have run. Carries the standard
    // columns from CLAUDE.md §6.5 like every other table.
    static const QString kCreate = QStringLiteral(
        "CREATE TABLE IF NOT EXISTS schema_version ("
        "    id           TEXT PRIMARY KEY NOT NULL,"
        "    version      INTEGER NOT NULL UNIQUE,"
        "    file_name    TEXT NOT NULL,"
        "    checksum     TEXT NOT NULL,"
        "    created_at   TEXT NOT NULL,"
        "    created_by   TEXT NOT NULL,"
        "    updated_at   TEXT NOT NULL,"
        "    updated_by   TEXT NOT NULL,"
        "    is_deleted   INTEGER NOT NULL DEFAULT 0,"
        "    origin_node  TEXT NOT NULL,"
        "    revision     INTEGER NOT NULL DEFAULT 1"
        ")");

    QSqlQuery query(m_database);
    if (!query.exec(kCreate)) {
        m_errorString = QStringLiteral("Could not create the schema_version table:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    return true;
}

bool MigrationRunner::discoverMigrations(QList<MigrationFile>* files)
{
    QDir dir(m_migrationsDirectory);
    if (!dir.exists()) {
        m_errorString = QStringLiteral("The migrations folder was not found:\n%1")
                            .arg(QDir::toNativeSeparators(m_migrationsDirectory));
        return false;
    }

    static const QRegularExpression namePattern(QStringLiteral("^(\\d+)_.+\\.sql$"));
    QHash<int, QString>             seenVersions;

    const QFileInfoList entries =
        dir.entryInfoList({QStringLiteral("*.sql")}, QDir::Files, QDir::Name);

    for (const QFileInfo& entry : entries) {
        const QRegularExpressionMatch match = namePattern.match(entry.fileName());
        if (!match.hasMatch()) {
            m_errorString = QStringLiteral("Migration file %1 is not named NNN_description.sql")
                                .arg(entry.fileName());
            return false;
        }

        MigrationFile file;
        file.version  = match.captured(1).toInt();
        file.fileName = entry.fileName();
        file.filePath = entry.absoluteFilePath();

        if (seenVersions.contains(file.version)) {
            m_errorString = QStringLiteral("Two migrations share the number %1: %2 and %3")
                                .arg(file.version)
                                .arg(seenVersions.value(file.version), file.fileName);
            return false;
        }
        seenVersions.insert(file.version, file.fileName);
        files->append(file);
    }

    std::sort(files->begin(), files->end(),
              [](const MigrationFile& a, const MigrationFile& b) { return a.version < b.version; });
    return true;
}

bool MigrationRunner::readRecordedChecksums(QHash<int, QString>* checksums)
{
    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral("SELECT version, checksum FROM schema_version"))) {
        m_errorString = QStringLiteral("Could not read the schema_version table:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    while (query.next()) {
        checksums->insert(query.value(0).toInt(), query.value(1).toString());
    }
    return true;
}

bool MigrationRunner::readMigrationFile(const MigrationFile& file, QString* sql)
{
    QFile handle(file.filePath);
    if (!handle.open(QIODevice::ReadOnly | QIODevice::Text)) {
        m_errorString = QStringLiteral("Could not read migration %1:\n%2")
                            .arg(file.fileName, handle.errorString());
        return false;
    }

    QTextStream stream(&handle);
    stream.setEncoding(QStringConverter::Utf8);
    *sql = stream.readAll();
    return true;
}

QString MigrationRunner::errorString() const
{
    return m_errorString;
}

QStringList MigrationRunner::appliedInLastRun() const
{
    return m_applied;
}

QString MigrationRunner::compiledInPath()
{
    return QStringLiteral(":/migrations");
}

bool MigrationRunner::highestAvailableVersion(int* version)
{
    m_errorString.clear();
    *version = 0;

    QList<MigrationFile> files;
    if (!discoverMigrations(&files)) {
        return false;
    }

    // Sorted ascending by discoverMigrations(), so the last one is the
    // highest. An empty folder is not an error here — it means this program
    // carries no migrations, and every backup would then be "newer", which is
    // the honest answer.
    if (!files.isEmpty()) {
        *version = files.last().version;
    }
    return true;
}

QString MigrationRunner::tableRebuildMarker()
{
    return QStringLiteral("-- MIGRATION-MODE: TABLE-REBUILD");
}
