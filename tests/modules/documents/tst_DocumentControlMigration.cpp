#include "DocumentTestSupport.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QtTest>

using namespace DocumentTestSupport;

// Migrations 017 and 018 against a database that really has 016-era data in
// it (document-control-register-spec.md §9): a vessel, a Manual, a
// Collection, a File document, a whole-manual revision, a page revision and a
// file version.
//
// Both migrations are additive — ADD COLUMN and CREATE only — which is
// exactly the claim worth testing, because an additive migration that is
// quietly not additive is the kind of mistake that shows up as a missing
// manual rather than as an error. So every row is counted before and after,
// the published numbers are read back, and `foreign_key_check` has to come
// back empty.
class TestDocumentControlMigration : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void everyRowSurvivesBothMigrations();
    void existingDocumentsStartAtRevisionOne();
    void publishedNumbersAreUntouched();
    void existingDocumentsApplyToTheWholeFleet();
    void oldRevisionsHaveNoChangeTypeOrEffectiveDate();
    void everyVesselsTypeIsEmpty();
    void theNewTablesAndColumnsAreThere();
    void foreignKeyCheckIsClean();

private:
    void seedRealData();
    void runTheNewMigrations();

    QSqlDatabase db();
    int          count(const QString& table);

    QString m_connectionName;

    QString m_vesselId     = QStringLiteral("vessel-1");
    QString m_manualId     = QStringLiteral("doc-manual");
    QString m_collectionId = QStringLiteral("doc-collection");
    QString m_fileId       = QStringLiteral("doc-file");
    QString m_pageId       = QStringLiteral("page-1");
};

QSqlDatabase TestDocumentControlMigration::db()
{
    return QSqlDatabase::database(m_connectionName);
}

int TestDocumentControlMigration::count(const QString& table)
{
    QSqlDatabase connection = db();
    return rowCountOf(connection, table);
}

void TestDocumentControlMigration::init()
{
    m_connectionName = QStringLiteral("ctrlmig_%1").arg(QTest::currentTestFunction());

    // Stops before 017, so the rows below go into the schema as it stood for
    // steps 1 to 3c — the only starting point that proves anything about an
    // update to an installed copy.
    QVERIFY(openDatabaseAtVersion(m_connectionName, 16));
    seedRealData();
}

void TestDocumentControlMigration::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentControlMigration::seedRealData()
{
    QSqlDatabase connection = db();
    seedVessel(connection, m_vesselId, QStringLiteral("MV Test"), QStringLiteral("9111111"));

    const QString audit = QStringLiteral(
        "'2026-01-01T00:00:00Z', 'SEED', '2026-01-01T00:00:00Z', 'SEED', 0, 'OFFICE', 1");
    const QString auditColumns = QStringLiteral(
        "created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision");

    const auto run = [&connection](const QString& sql) {
        QSqlQuery query(connection);
        QVERIFY2(query.exec(sql),
                 qPrintable(sql + QStringLiteral(" -> ") + query.lastError().text()));
    };

    // One document of each of §5's three kinds, which is what the spec asks
    // this suite to carry across.
    run(QStringLiteral("INSERT INTO document_space (id, name, kind, vessel_id, position, %1)"
                       " VALUES ('%2', 'Deck Manual', 'MANUAL', NULL, 0, %3)")
            .arg(auditColumns, m_manualId, audit));
    run(QStringLiteral("INSERT INTO document_space (id, name, kind, vessel_id, position, %1)"
                       " VALUES ('%2', 'Standing Orders', 'COLLECTION', '%3', 1, %4)")
            .arg(auditColumns, m_collectionId, m_vesselId, audit));
    run(QStringLiteral("INSERT INTO document_space (id, name, kind, vessel_id, position, %1)"
                       " VALUES ('%2', 'GA Plan', 'FILE', '%3', 2, %4)")
            .arg(auditColumns, m_fileId, m_vesselId, audit));

    run(QStringLiteral("INSERT INTO document_page"
                       " (id, space_id, parent_id, position, draft_title, draft_content,"
                       "  withdraw_pending, %1)"
                       " VALUES ('%2', '%3', NULL, 0, 'Chapter 1', '<p>mooring</p>', 0, %4)")
            .arg(auditColumns, m_pageId, m_manualId, audit));

    // The manual's Rev 1 and the page revision issued with it — the numbers
    // §6 promises not to renumber.
    run(QStringLiteral("INSERT INTO document_space_revision (id, space_id, number, note, %1)"
                       " VALUES ('rev-space-1', '%2', 1, 'First issue', %3)")
            .arg(auditColumns, m_manualId, audit));
    run(QStringLiteral("INSERT INTO document_page_revision"
                       " (id, page_id, number, space_revision_id, title, content, note,"
                       "  plain_text, %1)"
                       " VALUES ('rev-page-1', '%2', 1, 'rev-space-1', 'Chapter 1',"
                       "         '<p>mooring</p>', NULL, 'mooring', %3)")
            .arg(auditColumns, m_pageId, audit));

    // And the File document's own Rev 1, which is a space revision with a
    // file version hanging off it.
    run(QStringLiteral("INSERT INTO document_space_revision (id, space_id, number, note, %1)"
                       " VALUES ('rev-file-1', '%2', 1, 'As built', %3)")
            .arg(auditColumns, m_fileId, audit));

    QSqlQuery version(connection);
    version.prepare(QStringLiteral(
        "INSERT INTO document_file_version"
        " (id, space_id, sequence, data, size_bytes, mime_type, original_file_name,"
        "  label, note, created_at, created_by, updated_at, updated_by,"
        "  is_deleted, origin_node, revision)"
        " VALUES ('fver-1', ?, 1, ?, 9, 'application/pdf', 'ga.pdf',"
        "         'Rev 1 — approved', NULL,"
        "         '2026-01-01T00:00:00Z', 'SEED', '2026-01-01T00:00:00Z', 'SEED',"
        "         0, 'OFFICE', 1)"));
    version.addBindValue(m_fileId);
    version.addBindValue(QByteArray("pdf bytes"));
    QVERIFY2(version.exec(), qPrintable(version.lastError().text()));

    // The revision names the version, not the other way round (016): that is
    // what makes a File document's "Rev 1" counted the same way a manual's is.
    run(QStringLiteral("UPDATE document_space_revision SET file_version_id = 'fver-1'"
                       " WHERE id = 'rev-file-1'"));
}

void TestDocumentControlMigration::runTheNewMigrations()
{
    QSqlDatabase connection = db();
    QString      error;
    QVERIFY2(runRemainingMigrations(connection, &error), qPrintable(error));
}

void TestDocumentControlMigration::everyRowSurvivesBothMigrations()
{
    // Counted first, so the assertions compare the database with itself
    // rather than with numbers written down in this file.
    const int vessels        = count(QStringLiteral("vessel"));
    const int documents      = count(QStringLiteral("document_space"));
    const int pages          = count(QStringLiteral("document_page"));
    const int spaceRevisions = count(QStringLiteral("document_space_revision"));
    const int pageRevisions  = count(QStringLiteral("document_page_revision"));
    const int fileVersions   = count(QStringLiteral("document_file_version"));

    runTheNewMigrations();

    QCOMPARE(count(QStringLiteral("vessel")), vessels);
    QCOMPARE(count(QStringLiteral("document_space")), documents);
    QCOMPARE(count(QStringLiteral("document_page")), pages);
    QCOMPARE(count(QStringLiteral("document_space_revision")), spaceRevisions);
    QCOMPARE(count(QStringLiteral("document_page_revision")), pageRevisions);
    QCOMPARE(count(QStringLiteral("document_file_version")), fileVersions);

    // And the rows are still themselves, not defaults: an additive migration
    // that rebuilt the table could keep the count and lose the contents.
    QSqlQuery query(db());
    QVERIFY(query.exec(QStringLiteral(
        "SELECT name, kind, vessel_id, position, created_by, origin_node"
        " FROM document_space ORDER BY position")));

    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("Deck Manual"));
    QCOMPARE(query.value(1).toString(), QStringLiteral("MANUAL"));
    QVERIFY(query.value(2).isNull()); // a Company document
    QCOMPARE(query.value(4).toString(), QStringLiteral("SEED"));
    QCOMPARE(query.value(5).toString(), QStringLiteral("OFFICE"));

    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("Standing Orders"));
    QCOMPARE(query.value(1).toString(), QStringLiteral("COLLECTION"));
    QCOMPARE(query.value(2).toString(), m_vesselId);

    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("GA Plan"));
    QCOMPARE(query.value(1).toString(), QStringLiteral("FILE"));
}

void TestDocumentControlMigration::existingDocumentsStartAtRevisionOne()
{
    runTheNewMigrations();

    // §6: Rev 0 is for documents created from now on. A document whose
    // history already says Rev 1 keeps saying Rev 1, because renumbering a
    // published record is not something this program may do.
    QSqlQuery query(db());
    QVERIFY(query.exec(QStringLiteral("SELECT id, first_revision_number FROM document_space")));
    int seen = 0;
    while (query.next()) {
        QCOMPARE(query.value(1).toInt(), 1);
        ++seen;
    }
    QCOMPARE(seen, 3);
}

void TestDocumentControlMigration::publishedNumbersAreUntouched()
{
    runTheNewMigrations();

    QSqlQuery query(db());
    QVERIFY(query.exec(QStringLiteral(
        "SELECT number, note FROM document_space_revision ORDER BY id")));

    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);
    QCOMPARE(query.value(1).toString(), QStringLiteral("As built")); // rev-file-1

    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);
    QCOMPARE(query.value(1).toString(), QStringLiteral("First issue")); // rev-space-1

    QVERIFY(query.exec(QStringLiteral(
        "SELECT number, title, space_revision_id FROM document_page_revision")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);
    QCOMPARE(query.value(1).toString(), QStringLiteral("Chapter 1"));
    QCOMPARE(query.value(2).toString(), QStringLiteral("rev-space-1"));
}

void TestDocumentControlMigration::existingDocumentsApplyToTheWholeFleet()
{
    runTheNewMigrations();

    // §5: 'ALL' is the right reading of a company manual written before
    // anybody asked the question, and the migration's DEFAULT says so.
    QSqlQuery query(db());
    QVERIFY(query.exec(QStringLiteral("SELECT applies_to FROM document_space")));
    int seen = 0;
    while (query.next()) {
        QCOMPARE(query.value(0).toString(), QStringLiteral("ALL"));
        ++seen;
    }
    QCOMPARE(seen, 3);

    // And nothing was invented beside them: "applies to all" is said by the
    // column, not by rows naming every vessel.
    QCOMPARE(count(QStringLiteral("document_applies_to")), 0);
}

void TestDocumentControlMigration::oldRevisionsHaveNoChangeTypeOrEffectiveDate()
{
    runTheNewMigrations();

    // §3.2: inventing a change type for a revision the office already signed
    // off is not this program's to do. Those read as "—", which starts with
    // the columns being genuinely empty.
    QSqlQuery query(db());
    QVERIFY(query.exec(QStringLiteral(
        "SELECT change_type_id, effective_date FROM document_space_revision")));
    int seen = 0;
    while (query.next()) {
        QVERIFY(query.value(0).isNull());
        QVERIFY(query.value(1).isNull());
        ++seen;
    }
    QCOMPARE(seen, 2);

    QVERIFY(query.exec(QStringLiteral(
        "SELECT change_type_id, effective_date FROM document_page_revision")));
    QVERIFY(query.next());
    QVERIFY(query.value(0).isNull());
    QVERIFY(query.value(1).isNull());
}

void TestDocumentControlMigration::everyVesselsTypeIsEmpty()
{
    runTheNewMigrations();

    // §4: NULL on every vessel that already exists. The developer fills it in
    // once per ship, and until then that vessel matches only "All vessels"
    // and "named vessels" (§5) — which is why guessing here would be worse
    // than leaving it empty.
    QSqlQuery query(db());
    QVERIFY(query.exec(QStringLiteral("SELECT vessel_type_id FROM vessel")));
    QVERIFY(query.next());
    QVERIFY(query.value(0).isNull());

    // Nothing is seeded by the migration either: the lists are written by
    // ensureSeeded() into an empty list only (017's own reasoning).
    QCOMPARE(count(QStringLiteral("lookup_item")), 0);
}

void TestDocumentControlMigration::theNewTablesAndColumnsAreThere()
{
    runTheNewMigrations();

    QSqlDatabase connection = db();
    QVERIFY(tableExists(connection, QStringLiteral("lookup_item")));
    QVERIFY(tableExists(connection, QStringLiteral("document_applies_to")));
    QVERIFY(tableExists(connection, QStringLiteral("document_review")));

    // The columns the register reads, asked for by name: a migration that
    // ran and added one fewer column than it meant to would otherwise be
    // found by a screen rather than by a test.
    QSqlQuery query(connection);
    QVERIFY2(query.exec(QStringLiteral(
                 "SELECT document_number, owner_department_id, applies_to,"
                 "       review_interval_months, first_revision_number, archived_at,"
                 "       archived_reason"
                 " FROM document_space")),
             qPrintable(query.lastError().text()));
}

void TestDocumentControlMigration::foreignKeyCheckIsClean()
{
    runTheNewMigrations();

    // §9 asks for this by name, and it is the one check an additive
    // migration can still fail: a new REFERENCES clause on an existing table
    // is checked against the rows already in it.
    QSqlQuery check(db());
    QVERIFY2(check.exec(QStringLiteral("PRAGMA foreign_key_check")),
             qPrintable(check.lastError().text()));
    QStringList offenders;
    while (check.next()) {
        offenders << QStringLiteral("%1 row %2 -> %3")
                         .arg(check.value(0).toString(), check.value(1).toString(),
                              check.value(2).toString());
    }
    QVERIFY2(offenders.isEmpty(), qPrintable(offenders.join(QStringLiteral("; "))));

    // And the runner put enforcement back on afterwards, which 016's suite
    // established as the thing to check after any migration.
    QSqlQuery keys(db());
    QVERIFY(keys.exec(QStringLiteral("PRAGMA foreign_keys")));
    QVERIFY(keys.next());
    QCOMPARE(keys.value(0).toInt(), 1);
}

QTEST_MAIN(TestDocumentControlMigration)
#include "tst_DocumentControlMigration.moc"
