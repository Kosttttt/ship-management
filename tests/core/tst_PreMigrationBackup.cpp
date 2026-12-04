#include "core/MigrationRunner.h"
#include "core/PreMigrationBackup.h"

#include <QDir>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

// **documents-discoverability-spec.md §7: the backup before a database
// update.**
//
// The promise this suite holds the code to is the one that matters: *if the
// copy cannot be made, the migration does not run*. Everything else here —
// the name, the pruning — is housekeeping around that one rule.
//
// Every test works inside a QTemporaryDir of its own: its own database file,
// its own migrations folder and its own backup folder. Nothing here can
// reach the real data folder or the real migrations (CLAUDE.md §10.1), and
// the migrations are small ones written by the test, so what is asserted is
// the runner's behaviour rather than the project's schema.
class TestPreMigrationBackup : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theNameSaysWhichMigrationWasAboutToRun();
    void aPendingMigrationOnAnExistingDatabaseIsCopiedFirst();
    void aFailedCopyStopsTheMigrationAndLeavesTheDatabaseAlone();
    void aBrandNewDatabaseIsNotCopied();
    void nothingIsCopiedWhenThereIsNothingToApply();
    void onlyTheFiveNewestCopiesAreKept();
    void pruningNeverTouchesAnotherKindOfFile();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString migrationsFolder() const { return QDir(m_work).filePath(QStringLiteral("migrations")); }
    QString backupFolder() const { return QDir(m_work).filePath(QStringLiteral("backups")); }
    QString databasePath() const
    {
        return QDir(m_work).filePath(QStringLiteral("ship-management.db"));
    }

    void writeMigration(const QString& fileName, const QString& sql);
    bool tableExists(const QString& tableName);
    int  appliedCount();

    // The pre-migration copies in the backup folder, by name.
    QStringList copies() const;

    // Whether a copy — opened as a database of its own — has this table.
    bool copyHasTable(const QString& fileName, const QString& tableName);

    // A file of our own naming, written straight to disk: pruning is about
    // names and dates, and making seven real database copies to test it
    // would say nothing extra.
    void touchCopy(int version, const QDateTime& when);
    void touchFile(const QString& fileName);

    QString       m_connectionName;
    QString       m_work;
    QTemporaryDir m_folder;
};

void TestPreMigrationBackup::init()
{
    QVERIFY(m_folder.isValid());
    m_work = m_folder.filePath(QString::fromLatin1(QTest::currentTestFunction()));
    QVERIFY(QDir().mkpath(migrationsFolder()));
    QVERIFY(QDir().mkpath(backupFolder()));

    // A file-backed database, not :memory:, because a copy of it is the whole
    // subject here.
    m_connectionName = QStringLiteral("premig_%1").arg(QTest::currentTestFunction());
    QSqlDatabase db  = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(databasePath());
    QVERIFY2(db.open(), qPrintable(db.lastError().text()));
}

void TestPreMigrationBackup::cleanup()
{
    {
        QSqlDatabase db = database();
        if (db.isOpen()) {
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(m_connectionName);
}

void TestPreMigrationBackup::writeMigration(const QString& fileName, const QString& sql)
{
    QFile file(QDir(migrationsFolder()).filePath(fileName));
    QVERIFY2(file.open(QIODevice::WriteOnly | QIODevice::Text), qPrintable(fileName));
    file.write(sql.toUtf8());
    file.close();
}

bool TestPreMigrationBackup::tableExists(const QString& tableName)
{
    QSqlQuery query(database());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM sqlite_master "
                                 "WHERE type = 'table' AND name = ?"));
    query.addBindValue(tableName);
    return query.exec() && query.next() && query.value(0).toInt() == 1;
}

int TestPreMigrationBackup::appliedCount()
{
    QSqlQuery query(database());
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM schema_version")) || !query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}

QStringList TestPreMigrationBackup::copies() const
{
    QStringList ours;
    const QFileInfoList entries =
        QDir(backupFolder()).entryInfoList(QDir::Files, QDir::Name);
    for (const QFileInfo& entry : entries) {
        if (PreMigrationBackup::isPreMigrationFileName(entry.fileName())) {
            ours.append(entry.fileName());
        }
    }
    return ours;
}

bool TestPreMigrationBackup::copyHasTable(const QString& fileName, const QString& tableName)
{
    const QString name = QStringLiteral("premig_copy_%1").arg(QTest::currentTestFunction());
    bool          found = false;
    {
        QSqlDatabase copy = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
        copy.setDatabaseName(QDir(backupFolder()).filePath(fileName));
        if (copy.open()) {
            QSqlQuery query(copy);
            query.prepare(QStringLiteral("SELECT COUNT(*) FROM sqlite_master "
                                         "WHERE type = 'table' AND name = ?"));
            query.addBindValue(tableName);
            found = query.exec() && query.next() && query.value(0).toInt() == 1;
            copy.close();
        }
    }
    QSqlDatabase::removeDatabase(name);
    return found;
}

void TestPreMigrationBackup::touchCopy(int version, const QDateTime& when)
{
    touchFile(PreMigrationBackup::fileNameFor(version, when));
}

void TestPreMigrationBackup::touchFile(const QString& fileName)
{
    QFile file(QDir(backupFolder()).filePath(fileName));
    QVERIFY2(file.open(QIODevice::WriteOnly), qPrintable(fileName));
    file.write(QByteArrayLiteral("not a real database"));
    file.close();
}

void TestPreMigrationBackup::theNameSaysWhichMigrationWasAboutToRun()
{
    // §7's name. The number is the first outstanding migration, padded like
    // the migration files themselves, and the timestamp sorts as text in the
    // order it sorts in time.
    const QDateTime when(QDate(2026, 12, 4), QTime(10, 30, 0));
    QCOMPARE(PreMigrationBackup::fileNameFor(16, when),
             QStringLiteral("ship-management.before-migration-016-2026-12-04_103000.db"));

    QVERIFY(PreMigrationBackup::isPreMigrationFileName(
        QStringLiteral("ship-management.before-migration-016-2026-12-04_103000.db")));

    // Not ours: the daily automatic backup, a manual one, the live database.
    QVERIFY(!PreMigrationBackup::isPreMigrationFileName(
        QStringLiteral("ship-management.OFFICE.2026-12-04.db")));
    QVERIFY(!PreMigrationBackup::isPreMigrationFileName(
        QStringLiteral("ship-management.backup-2026-12-04_103000.db")));
    QVERIFY(!PreMigrationBackup::isPreMigrationFileName(QStringLiteral("ship-management.db")));
}

void TestPreMigrationBackup::aPendingMigrationOnAnExistingDatabaseIsCopiedFirst()
{
    // An existing database: one migration already applied, with data in it.
    writeMigration(QStringLiteral("001_alpha.sql"),
                   QStringLiteral("CREATE TABLE alpha (id TEXT PRIMARY KEY);\n"
                                  "INSERT INTO alpha (id) VALUES ('a');"));
    {
        QSqlDatabase    db = database(); // a named one: the runner takes a reference
        MigrationRunner first(db, migrationsFolder());
        QVERIFY2(first.run(), qPrintable(first.errorString()));
        QVERIFY2(first.backupWrittenInLastRun().isEmpty(),
                 "no folder was configured, so §7 did not apply");
    }

    // Now a pending one, and a folder to copy into.
    writeMigration(QStringLiteral("002_beta.sql"),
                   QStringLiteral("CREATE TABLE beta (id TEXT PRIMARY KEY);"));

    QSqlDatabase    db = database(); // a named one: the runner takes a reference
    MigrationRunner second(db, migrationsFolder());
    second.setBackupFolder(backupFolder());
    QVERIFY2(second.run(), qPrintable(second.errorString()));

    // §7: the copy was made, and it is a real database rather than a file
    // copy of a half-written one — it has the first migration's table and
    // the row in it, and not the second migration's table, because it was
    // taken *before* that ran.
    QCOMPARE(copies().size(), 1);
    const QString name = copies().constFirst();
    QVERIFY2(name.startsWith(QStringLiteral("ship-management.before-migration-002-")),
             qPrintable(name));
    QCOMPARE(second.backupWrittenInLastRun(), QDir(backupFolder()).filePath(name));

    QVERIFY2(copyHasTable(name, QStringLiteral("alpha")), "the copy is a complete database");
    QVERIFY2(!copyHasTable(name, QStringLiteral("beta")),
             "the copy is of the database as it was before the update");

    // And the update itself did happen.
    QVERIFY(tableExists(QStringLiteral("beta")));
}

void TestPreMigrationBackup::aFailedCopyStopsTheMigrationAndLeavesTheDatabaseAlone()
{
    writeMigration(QStringLiteral("001_alpha.sql"),
                   QStringLiteral("CREATE TABLE alpha (id TEXT PRIMARY KEY);"));
    {
        QSqlDatabase    db = database(); // a named one: the runner takes a reference
        MigrationRunner first(db, migrationsFolder());
        QVERIFY2(first.run(), qPrintable(first.errorString()));
    }
    const int before = appliedCount();
    QCOMPARE(before, 1);

    writeMigration(QStringLiteral("002_beta.sql"),
                   QStringLiteral("CREATE TABLE beta (id TEXT PRIMARY KEY);"));

    // A folder that is not there — the unplugged drive, the cloud folder
    // that is not running. The backup cannot be written.
    QSqlDatabase    db = database(); // a named one: the runner takes a reference
    MigrationRunner runner(db, migrationsFolder());
    runner.setBackupFolder(QDir(m_work).filePath(QStringLiteral("not-mounted")));

    QVERIFY2(!runner.run(), "§7: if the copy fails, don't migrate");

    // **The point of the whole section**: nothing was applied.
    QVERIFY2(!tableExists(QStringLiteral("beta")), "the update did not start");
    QCOMPARE(appliedCount(), before);
    QVERIFY(runner.backupWrittenInLastRun().isEmpty());

    // And it says why, in words that name both halves of it.
    QVERIFY2(runner.errorString().contains(QStringLiteral("backed up")),
             qPrintable(runner.errorString()));
    QVERIFY2(runner.errorString().contains(QStringLiteral("not been changed")),
             qPrintable(runner.errorString()));
}

void TestPreMigrationBackup::aBrandNewDatabaseIsNotCopied()
{
    // §7: "A brand-new empty database needs no copy." There is nothing in it
    // anybody could want back, and a first run would otherwise leave a copy
    // of an empty file on every fresh installation.
    writeMigration(QStringLiteral("001_alpha.sql"),
                   QStringLiteral("CREATE TABLE alpha (id TEXT PRIMARY KEY);"));
    writeMigration(QStringLiteral("002_beta.sql"),
                   QStringLiteral("CREATE TABLE beta (id TEXT PRIMARY KEY);"));

    QSqlDatabase    db = database(); // a named one: the runner takes a reference
    MigrationRunner runner(db, migrationsFolder());
    runner.setBackupFolder(backupFolder());
    QVERIFY2(runner.run(), qPrintable(runner.errorString()));

    QVERIFY(runner.backupWrittenInLastRun().isEmpty());
    QVERIFY(copies().isEmpty());
    QVERIFY(tableExists(QStringLiteral("beta")));
}

void TestPreMigrationBackup::nothingIsCopiedWhenThereIsNothingToApply()
{
    // The ordinary start: an up-to-date database. A copy every morning would
    // be pointless and would push the five useful ones out.
    writeMigration(QStringLiteral("001_alpha.sql"),
                   QStringLiteral("CREATE TABLE alpha (id TEXT PRIMARY KEY);"));
    {
        QSqlDatabase    db = database(); // a named one: the runner takes a reference
        MigrationRunner first(db, migrationsFolder());
        QVERIFY2(first.run(), qPrintable(first.errorString()));
    }

    QSqlDatabase    db = database(); // a named one: the runner takes a reference
    MigrationRunner again(db, migrationsFolder());
    again.setBackupFolder(backupFolder());
    QVERIFY2(again.run(), qPrintable(again.errorString()));

    QVERIFY(again.backupWrittenInLastRun().isEmpty());
    QVERIFY(copies().isEmpty());
}

void TestPreMigrationBackup::onlyTheFiveNewestCopiesAreKept()
{
    // §7: "keep the last 5 of these". Seven in, two gone, and the five that
    // stay are the five newest.
    for (int day = 1; day <= 7; ++day) {
        touchCopy(10 + day, QDateTime(QDate(2026, 12, day), QTime(8, 0, 0)));
    }
    QCOMPARE(copies().size(), 7);

    QStringList removed;
    QCOMPARE(PreMigrationBackup::prune(backupFolder(), PreMigrationBackup::kKeepNewest, &removed),
             2);
    QCOMPARE(removed.size(), 2);

    const QStringList left = copies();
    QCOMPARE(left.size(), 5);
    for (const QString& name : left) {
        QVERIFY2(!name.contains(QStringLiteral("2026-12-01")), qPrintable(name));
        QVERIFY2(!name.contains(QStringLiteral("2026-12-02")), qPrintable(name));
    }
    QVERIFY(left.contains(
        PreMigrationBackup::fileNameFor(17, QDateTime(QDate(2026, 12, 7), QTime(8, 0, 0)))));
}

void TestPreMigrationBackup::pruningNeverTouchesAnotherKindOfFile()
{
    // §7: "never touch other files". The data folder holds the daily
    // backups, manual ones and whatever else somebody keeps there, and
    // pruning deletes only the names this module writes itself.
    const QStringList others{QStringLiteral("ship-management.OFFICE.2026-12-01.db"),
                             QStringLiteral("ship-management.backup-2026-11-30_120000.db"),
                             QStringLiteral("ship-management.db"),
                             QStringLiteral("notes.txt")};
    for (const QString& name : others) {
        touchFile(name);
    }
    for (int day = 1; day <= 7; ++day) {
        touchCopy(20 + day, QDateTime(QDate(2026, 12, day), QTime(9, 0, 0)));
    }

    QCOMPARE(PreMigrationBackup::prune(backupFolder(), PreMigrationBackup::kKeepNewest), 2);

    for (const QString& name : others) {
        QVERIFY2(QFile::exists(QDir(backupFolder()).filePath(name)), qPrintable(name));
    }
}

QTEST_MAIN(TestPreMigrationBackup)
#include "tst_PreMigrationBackup.moc"
