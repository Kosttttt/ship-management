#include "core/MigrationRunner.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

// Each test gets a private in-memory database and a private folder of
// migration files, so no test can influence another and none of them touch the
// real application database.
class TestMigrationRunner : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void appliesMigrationToEmptyDatabase();
    void recordsVersionAndFileName();
    void secondRunAppliesNothing();
    void appliesInNumericOrder();
    void appliesSeveralStatementsFromOneFile();
    void ignoresSemicolonsInCommentsAndStrings();
    void failedMigrationIsRolledBackEntirely();
    void rejectsEditedMigration();
    void rejectsBadlyNamedFile();
    void rejectsDuplicateVersionNumbers();
    void reportsMissingMigrationsFolder();

    // The table-rebuild mode (document-library-spec.md §3.1).
    void plainModeCannotDropAReferencedTable();
    void tableRebuildModeDropsAReferencedTable();
    void tableRebuildRefusesToCommitBrokenReferences();
    void markerIsRecognisedOnlyOnALineOfItsOwn();

private:
    void writeMigration(const QString& fileName, const QString& sql);
    bool tableExists(const QString& tableName);
    int  rowCountOf(const QString& tableName);

    // For the table-rebuild tests. Foreign keys are off by default on a new
    // SQLite connection, and the whole point of the mode is what happens
    // when they are on, so these tests turn them on as Database.cpp does.
    void    turnOnForeignKeys();
    bool    foreignKeysAreOn();
    void    writeParentAndChild();
    QString rebuildSql(bool copyTheRows);

    std::unique_ptr<QTemporaryDir> m_folder;
    QString                        m_connectionName;
};

void TestMigrationRunner::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY2(m_folder->isValid(), "could not create a temporary migrations folder");

    m_connectionName = QStringLiteral("test_%1").arg(QTest::currentTestFunction());

    QSqlDatabase database =
        QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    database.setDatabaseName(QStringLiteral(":memory:"));
    QVERIFY2(database.open(), "could not open an in-memory SQLite database");
}

void TestMigrationRunner::cleanup()
{
    {
        QSqlDatabase database = QSqlDatabase::database(m_connectionName);
        if (database.isOpen()) {
            database.close();
        }
    }
    QSqlDatabase::removeDatabase(m_connectionName);
    m_folder.reset();
}

void TestMigrationRunner::writeMigration(const QString& fileName, const QString& sql)
{
    QFile file(QDir(m_folder->path()).filePath(fileName));
    QVERIFY2(file.open(QIODevice::WriteOnly | QIODevice::Text),
             qPrintable(QStringLiteral("could not write %1").arg(fileName)));
    file.write(sql.toUtf8());
    file.close();
}

bool TestMigrationRunner::tableExists(const QString& tableName)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM sqlite_master"
                                 " WHERE type = 'table' AND name = ?"));
    query.addBindValue(tableName);
    return query.exec() && query.next() && query.value(0).toInt() == 1;
}

int TestMigrationRunner::rowCountOf(const QString& tableName)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM %1").arg(tableName)) || !query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}

void TestMigrationRunner::appliesMigrationToEmptyDatabase()
{
    writeMigration(QStringLiteral("001_create_vessel.sql"),
                   QStringLiteral("CREATE TABLE vessel (id TEXT PRIMARY KEY);"));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, m_folder->path());

    QVERIFY2(runner.run(), qPrintable(runner.errorString()));
    QVERIFY(tableExists(QStringLiteral("vessel")));
    QVERIFY(tableExists(QStringLiteral("schema_version")));
    QCOMPARE(runner.appliedInLastRun().size(), 1);
}

void TestMigrationRunner::recordsVersionAndFileName()
{
    writeMigration(QStringLiteral("007_create_thing.sql"),
                   QStringLiteral("CREATE TABLE thing (id TEXT PRIMARY KEY);"));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, m_folder->path());
    QVERIFY2(runner.run(), qPrintable(runner.errorString()));

    QSqlQuery query(database);
    QVERIFY(query.exec(QStringLiteral(
        "SELECT version, file_name, checksum, created_by, is_deleted FROM schema_version")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 7);
    QCOMPARE(query.value(1).toString(), QStringLiteral("007_create_thing.sql"));
    QVERIFY(!query.value(2).toString().isEmpty());
    QCOMPARE(query.value(3).toString(), QStringLiteral("SYSTEM"));
    QCOMPARE(query.value(4).toInt(), 0);
}

void TestMigrationRunner::secondRunAppliesNothing()
{
    writeMigration(QStringLiteral("001_create_vessel.sql"),
                   QStringLiteral("CREATE TABLE vessel (id TEXT PRIMARY KEY);"));

    QSqlDatabase database = QSqlDatabase::database(m_connectionName);

    MigrationRunner first(database, m_folder->path());
    QVERIFY2(first.run(), qPrintable(first.errorString()));
    QCOMPARE(first.appliedInLastRun().size(), 1);

    // The second run must be a no-op. If it re-ran the file, CREATE TABLE
    // would fail because the table already exists.
    MigrationRunner second(database, m_folder->path());
    QVERIFY2(second.run(), qPrintable(second.errorString()));
    QVERIFY(second.appliedInLastRun().isEmpty());
    QCOMPARE(rowCountOf(QStringLiteral("schema_version")), 1);
}

void TestMigrationRunner::appliesInNumericOrder()
{
    // 002 depends on the table 001 creates, so a wrong order fails outright.
    writeMigration(QStringLiteral("002_seed_vessel.sql"),
                   QStringLiteral("INSERT INTO vessel (id) VALUES ('abc');"));
    writeMigration(QStringLiteral("001_create_vessel.sql"),
                   QStringLiteral("CREATE TABLE vessel (id TEXT PRIMARY KEY);"));
    writeMigration(QStringLiteral("010_add_column.sql"),
                   QStringLiteral("ALTER TABLE vessel ADD COLUMN name TEXT;"));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, m_folder->path());

    QVERIFY2(runner.run(), qPrintable(runner.errorString()));

    const QStringList expected{QStringLiteral("001_create_vessel.sql"),
                               QStringLiteral("002_seed_vessel.sql"),
                               QStringLiteral("010_add_column.sql")};
    QCOMPARE(runner.appliedInLastRun(), expected);
    QCOMPARE(rowCountOf(QStringLiteral("vessel")), 1);
}

void TestMigrationRunner::appliesSeveralStatementsFromOneFile()
{
    writeMigration(QStringLiteral("001_create_vessel.sql"),
                   QStringLiteral("CREATE TABLE vessel (id TEXT PRIMARY KEY, imo TEXT);\n"
                                  "CREATE INDEX ix_vessel_imo ON vessel (imo);\n"
                                  "INSERT INTO vessel (id, imo) VALUES ('a', '9123456');\n"));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, m_folder->path());

    QVERIFY2(runner.run(), qPrintable(runner.errorString()));
    QCOMPARE(rowCountOf(QStringLiteral("vessel")), 1);
}

void TestMigrationRunner::ignoresSemicolonsInCommentsAndStrings()
{
    writeMigration(QStringLiteral("001_create_vessel.sql"),
                   QStringLiteral("-- a comment; with a semicolon in it\n"
                                  "/* a block comment; also with one */\n"
                                  "CREATE TABLE vessel (id TEXT PRIMARY KEY, note TEXT);\n"
                                  "INSERT INTO vessel (id, note) VALUES ('a', 'hello; world');\n"));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, m_folder->path());

    QVERIFY2(runner.run(), qPrintable(runner.errorString()));

    QSqlQuery query(database);
    QVERIFY(query.exec(QStringLiteral("SELECT note FROM vessel")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("hello; world"));
}

void TestMigrationRunner::failedMigrationIsRolledBackEntirely()
{
    writeMigration(QStringLiteral("001_create_vessel.sql"),
                   QStringLiteral("CREATE TABLE vessel (id TEXT PRIMARY KEY);"));
    // First statement is valid, second is not. Neither must survive.
    writeMigration(QStringLiteral("002_broken.sql"),
                   QStringLiteral("CREATE TABLE good_table (id TEXT PRIMARY KEY);\n"
                                  "CREATE TABLE oops (this is not valid sql);\n"));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, m_folder->path());

    QVERIFY(!runner.run());
    QVERIFY(runner.errorString().contains(QStringLiteral("002_broken.sql")));

    // 001 stayed applied; every part of 002 was undone.
    QVERIFY(tableExists(QStringLiteral("vessel")));
    QVERIFY(!tableExists(QStringLiteral("good_table")));
    QCOMPARE(rowCountOf(QStringLiteral("schema_version")), 1);
}

void TestMigrationRunner::rejectsEditedMigration()
{
    writeMigration(QStringLiteral("001_create_vessel.sql"),
                   QStringLiteral("CREATE TABLE vessel (id TEXT PRIMARY KEY);"));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner first(database, m_folder->path());
    QVERIFY2(first.run(), qPrintable(first.errorString()));

    // CLAUDE.md §6.6: an applied migration must never be edited.
    writeMigration(QStringLiteral("001_create_vessel.sql"),
                   QStringLiteral("CREATE TABLE vessel (id TEXT PRIMARY KEY, extra TEXT);"));

    MigrationRunner second(database, m_folder->path());
    QVERIFY(!second.run());
    QVERIFY(second.errorString().contains(QStringLiteral("has been changed")));
}

void TestMigrationRunner::rejectsBadlyNamedFile()
{
    writeMigration(QStringLiteral("create_vessel.sql"),
                   QStringLiteral("CREATE TABLE vessel (id TEXT PRIMARY KEY);"));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, m_folder->path());

    QVERIFY(!runner.run());
    QVERIFY(runner.errorString().contains(QStringLiteral("NNN_description.sql")));
}

void TestMigrationRunner::rejectsDuplicateVersionNumbers()
{
    // Two developers each adding "003" is the classic merge accident.
    writeMigration(QStringLiteral("003_one.sql"),
                   QStringLiteral("CREATE TABLE one (id TEXT PRIMARY KEY);"));
    writeMigration(QStringLiteral("003_two.sql"),
                   QStringLiteral("CREATE TABLE two (id TEXT PRIMARY KEY);"));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, m_folder->path());

    QVERIFY(!runner.run());
    QVERIFY(runner.errorString().contains(QStringLiteral("share the number 3")));
    QVERIFY(!tableExists(QStringLiteral("one")));
}

void TestMigrationRunner::reportsMissingMigrationsFolder()
{
    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, QStringLiteral("/no/such/folder/anywhere"));

    QVERIFY(!runner.run());
    QVERIFY(runner.errorString().contains(QStringLiteral("was not found")));
}

// ---------------------------------------------------------------------------
// The table-rebuild mode (document-library-spec.md §3.1). Tested here on its
// own, with throwaway migrations of two tables, rather than only through the
// real migration 016 — the mode is a piece of core, and what it does is
// "SQLite's procedure", not "whatever the documents module happens to need".
// ---------------------------------------------------------------------------

void TestMigrationRunner::turnOnForeignKeys()
{
    QSqlQuery pragma(QSqlDatabase::database(m_connectionName));
    QVERIFY(pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON")));
    QCOMPARE(foreignKeysAreOn(), true);
}

bool TestMigrationRunner::foreignKeysAreOn()
{
    QSqlQuery pragma(QSqlDatabase::database(m_connectionName));
    return pragma.exec(QStringLiteral("PRAGMA foreign_keys")) && pragma.next()
           && pragma.value(0).toInt() == 1;
}

// A parent table, a child table that references it, and one row in each.
// The starting point for every test below.
void TestMigrationRunner::writeParentAndChild()
{
    writeMigration(QStringLiteral("001_create_tables.sql"),
                   QStringLiteral("CREATE TABLE parent (id TEXT PRIMARY KEY NOT NULL,"
                                  " name TEXT NOT NULL);\n"
                                  "CREATE TABLE child (id TEXT PRIMARY KEY NOT NULL,"
                                  " parent_id TEXT NOT NULL,"
                                  " FOREIGN KEY (parent_id) REFERENCES parent (id));\n"
                                  "INSERT INTO parent (id, name) VALUES ('p1', 'first');\n"
                                  "INSERT INTO child (id, parent_id) VALUES ('c1', 'p1');"));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner first(database, m_folder->path());
    QVERIFY2(first.run(), qPrintable(first.errorString()));
}

// The rebuild as migration 016 does it: a new table with the wider shape,
// every row copied, the old one dropped, the new one renamed into place.
QString TestMigrationRunner::rebuildSql(bool copyTheRows)
{
    return QStringLiteral(
               "CREATE TABLE parent_new (id TEXT PRIMARY KEY NOT NULL, name TEXT,"
               " extra TEXT);\n")
           + (copyTheRows ? QStringLiteral("INSERT INTO parent_new (id, name)"
                                           " SELECT id, name FROM parent;\n")
                          : QString())
           + QStringLiteral("DROP TABLE parent;\n"
                            "ALTER TABLE parent_new RENAME TO parent;");
}

void TestMigrationRunner::plainModeCannotDropAReferencedTable()
{
    // Why the mode has to exist at all. With foreign keys on — which is how
    // Database.cpp opens every connection — DROP TABLE on a referenced table
    // performs an implicit DELETE FROM first, and that breaks child.parent_id.
    // Migration 011 got away with the plain path only because nothing
    // references the certificate table.
    turnOnForeignKeys();
    writeParentAndChild();

    writeMigration(QStringLiteral("002_rebuild_parent.sql"), rebuildSql(true));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, m_folder->path());

    QVERIFY(!runner.run());
    QVERIFY(runner.errorString().contains(QStringLiteral("rolled back")));

    // Rolled back whole: the original table and its row are untouched.
    QCOMPARE(rowCountOf(QStringLiteral("parent")), 1);
    QCOMPARE(rowCountOf(QStringLiteral("child")), 1);
    QCOMPARE(rowCountOf(QStringLiteral("schema_version")), 1);
}

void TestMigrationRunner::tableRebuildModeDropsAReferencedTable()
{
    turnOnForeignKeys();
    writeParentAndChild();

    writeMigration(QStringLiteral("002_rebuild_parent.sql"),
                   MigrationRunner::tableRebuildMarker() + QStringLiteral("\n")
                       + rebuildSql(true));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, m_folder->path());

    QVERIFY2(runner.run(), qPrintable(runner.errorString()));

    // The rebuilt table has the new column, the old row is still in it, and
    // the child row still points at a parent that is there.
    QCOMPARE(rowCountOf(QStringLiteral("parent")), 1);
    QCOMPARE(rowCountOf(QStringLiteral("child")), 1);

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QVERIFY(query.exec(QStringLiteral("SELECT p.name FROM child c"
                                      " JOIN parent p ON p.id = c.parent_id")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("first"));

    QVERIFY(query.exec(QStringLiteral("SELECT extra FROM parent")));
    QVERIFY(query.next());

    // And the connection is as it was found. A mode that left foreign keys
    // off would disable them for the rest of the program's run.
    QCOMPARE(foreignKeysAreOn(), true);
}

void TestMigrationRunner::tableRebuildRefusesToCommitBrokenReferences()
{
    turnOnForeignKeys();
    writeParentAndChild();

    // The mistake the procedure is meant to catch: the rows are not copied
    // across, so the child is left pointing at a parent that no longer
    // exists. Without foreign keys on, nothing would complain until somebody
    // read the page months later — which is why §3.1 insists the check runs
    // before the commit.
    writeMigration(QStringLiteral("002_rebuild_parent.sql"),
                   MigrationRunner::tableRebuildMarker() + QStringLiteral("\n")
                       + rebuildSql(false));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, m_folder->path());

    QVERIFY(!runner.run());
    QVERIFY(runner.errorString().contains(QStringLiteral("broken references")));
    QVERIFY(runner.errorString().contains(QStringLiteral("child")));

    // Rolled back cleanly: the parent row is back, nothing was recorded, and
    // foreign keys are on again.
    QCOMPARE(rowCountOf(QStringLiteral("parent")), 1);
    QCOMPARE(rowCountOf(QStringLiteral("child")), 1);
    QCOMPARE(rowCountOf(QStringLiteral("schema_version")), 1);
    QCOMPARE(foreignKeysAreOn(), true);

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QVERIFY2(!query.exec(QStringLiteral("SELECT extra FROM parent")),
             "the rebuilt table must not have survived the rollback");
}

void TestMigrationRunner::markerIsRecognisedOnlyOnALineOfItsOwn()
{
    // A migration that merely mentions the marker in a sentence must run the
    // ordinary way. Otherwise a comment explaining the procedure would
    // quietly switch it on.
    turnOnForeignKeys();
    writeParentAndChild();

    writeMigration(QStringLiteral("002_rebuild_parent.sql"),
                   QStringLiteral("-- Not the same thing as ")
                       + MigrationRunner::tableRebuildMarker()
                       + QStringLiteral(" on a line of its own.\n") + rebuildSql(true));

    QSqlDatabase    database = QSqlDatabase::database(m_connectionName);
    MigrationRunner runner(database, m_folder->path());

    QVERIFY2(!runner.run(), "a mention inside a sentence must not switch the mode on");
    QCOMPARE(rowCountOf(QStringLiteral("parent")), 1);
}


QTEST_MAIN(TestMigrationRunner)
#include "tst_MigrationRunner.moc"
