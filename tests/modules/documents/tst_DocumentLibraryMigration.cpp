#include "core/MigrationRunner.h"
#include "DocumentTestSupport.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QtTest>

using namespace DocumentTestSupport;

// Migration 016 against a database that really has 014/015 data in it
// (document-library-spec.md §3.2): pages, revisions, attachments, a withdrawn
// page, a manual revision and a search-index row.
//
// The point of this suite is the thing a migration can get wrong silently.
// A rebuild that drops a referenced table either loses rows or leaves
// children pointing at nothing, and neither shows up as an error — the
// program starts, the screen opens, and a manual is simply missing. So every
// row is counted and every link is followed back afterwards.
class TestDocumentLibraryMigration : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void everyRowSurvivesTheRebuild();
    void everyLinkStillResolves();
    void foreignKeyCheckIsCleanAndKeysAreBackOn();
    void aVesselLibraryMayNowHoldManyDocuments();
    void fileIsAnAcceptedKind();
    void theNewTablesAreThere();
    void withoutTheRebuildModeMigration016Fails();

private:
    // A database at version 015 with one of everything in it.
    void seedRealData();
    void runMigration016();

    QSqlDatabase db();
    int          count(const QString& table);

    QString m_connectionName;

    // What was seeded, so the assertions can name rows rather than counts
    // alone.
    QString m_vesselId       = QStringLiteral("vessel-1");
    QString m_companySpaceId = QStringLiteral("space-company");
    QString m_vesselSpaceId  = QStringLiteral("space-vessel");
    QString m_pageId         = QStringLiteral("page-1");
    QString m_withdrawnId    = QStringLiteral("page-withdrawn");
};

QSqlDatabase TestDocumentLibraryMigration::db()
{
    return QSqlDatabase::database(m_connectionName);
}

int TestDocumentLibraryMigration::count(const QString& table)
{
    QSqlDatabase connection = db();
    return rowCountOf(connection, table);
}

void TestDocumentLibraryMigration::init()
{
    m_connectionName = QStringLiteral("libmig_%1").arg(QTest::currentTestFunction());

    // Stops before 016, so the rows below are written into the schema as it
    // stood when the developer was using steps 1-3 — which is the only
    // starting point that proves anything.
    QVERIFY(openDatabaseAtVersion(m_connectionName, 15));
    seedRealData();
}

void TestDocumentLibraryMigration::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentLibraryMigration::seedRealData()
{
    QSqlDatabase connection = db();
    seedVessel(connection, m_vesselId, QStringLiteral("MV Test"), QStringLiteral("9111111"));

    const QString audit = QStringLiteral(
        "'2026-01-01T00:00:00Z', 'SEED', '2026-01-01T00:00:00Z', 'SEED', 0, 'OFFICE', 1");

    const auto run = [&connection](const QString& sql) {
        QSqlQuery query(connection);
        QVERIFY2(query.exec(sql), qPrintable(sql + QStringLiteral(" -> ")
                                             + query.lastError().text()));
    };

    // A company Manual and the vessel's automatic Collection — the two shapes
    // §3.2 names.
    run(QStringLiteral("INSERT INTO document_space"
                       " (id, name, kind, vessel_id, description, position, %1)"
                       " VALUES ('%2', 'Deck Manual', 'MANUAL', NULL, 'desc', 3, %3)")
            .arg(QStringLiteral("created_at, created_by, updated_at, updated_by,"
                                " is_deleted, origin_node, revision"),
                 m_companySpaceId, audit));

    run(QStringLiteral("INSERT INTO document_space"
                       " (id, name, kind, vessel_id, position, %1)"
                       " VALUES ('%2', 'MV Test', 'COLLECTION', '%3', 0, %4)")
            .arg(QStringLiteral("created_at, created_by, updated_at, updated_by,"
                                " is_deleted, origin_node, revision"),
                 m_vesselSpaceId, m_vesselId, audit));

    // A published page, and a page withdrawal waiting for the next revision
    // — the state 014 invented withdraw_pending for.
    run(QStringLiteral("INSERT INTO document_page"
                       " (id, space_id, parent_id, position, draft_title, draft_content,"
                       "  withdraw_pending, %1)"
                       " VALUES ('%2', '%3', NULL, 0, 'Draft title', '<p>draft</p>', 0, %4)")
            .arg(QStringLiteral("created_at, created_by, updated_at, updated_by,"
                                " is_deleted, origin_node, revision"),
                 m_pageId, m_companySpaceId, audit));

    run(QStringLiteral("INSERT INTO document_page"
                       " (id, space_id, parent_id, position, draft_title, draft_content,"
                       "  withdraw_pending, %1)"
                       " VALUES ('%2', '%3', '%4', 1, '', '', 1, %5)")
            .arg(QStringLiteral("created_at, created_by, updated_at, updated_by,"
                                " is_deleted, origin_node, revision"),
                 m_withdrawnId, m_companySpaceId, m_pageId, audit));

    // The manual's Rev 1, and the page revision that belongs to it.
    run(QStringLiteral("INSERT INTO document_space_revision"
                       " (id, space_id, number, note, %1)"
                       " VALUES ('rev-space-1', '%2', 1, 'First issue', %3)")
            .arg(QStringLiteral("created_at, created_by, updated_at, updated_by,"
                                " is_deleted, origin_node, revision"),
                 m_companySpaceId, audit));

    run(QStringLiteral("INSERT INTO document_page_revision"
                       " (id, page_id, number, space_revision_id, title, content, note,"
                       "  plain_text, %1)"
                       " VALUES ('rev-page-1', '%2', 1, 'rev-space-1', 'Chapter 1',"
                       "         '<p>mooring</p>', NULL, 'mooring', %3)")
            .arg(QStringLiteral("created_at, created_by, updated_at, updated_by,"
                                " is_deleted, origin_node, revision"),
                 m_pageId, audit));

    // 015's search index over that revision's text.
    run(QStringLiteral("INSERT INTO document_revision_text"
                       " (page_revision_id, page_id, body)"
                       " VALUES ('rev-page-1', '%1', 'mooring')")
            .arg(m_pageId));

    // An attachment with two versions, the published one linked to the page
    // revision.
    run(QStringLiteral("INSERT INTO document_attachment"
                       " (id, page_id, name, description, remove_pending, %1)"
                       " VALUES ('att-1', '%2', 'SM 73.docx', NULL, 0, %3)")
            .arg(QStringLiteral("created_at, created_by, updated_at, updated_by,"
                                " is_deleted, origin_node, revision"),
                 m_pageId, audit));

    for (int sequence = 1; sequence <= 2; ++sequence) {
        QSqlQuery insert(connection);
        insert.prepare(QStringLiteral(
            "INSERT INTO document_attachment_version"
            " (id, attachment_id, sequence, data, size_bytes, mime_type,"
            "  original_file_name, note, created_at, created_by, updated_at, updated_by,"
            "  is_deleted, origin_node, revision)"
            " VALUES (?, 'att-1', ?, ?, ?, 'application/octet-stream', 'SM 73.docx', NULL,"
            "         '2026-01-01T00:00:00Z', 'SEED', '2026-01-01T00:00:00Z', 'SEED',"
            "         0, 'OFFICE', 1)"));
        insert.addBindValue(QStringLiteral("ver-%1").arg(sequence));
        insert.addBindValue(sequence);
        insert.addBindValue(QByteArray("file bytes ") + QByteArray::number(sequence));
        insert.addBindValue(13);
        QVERIFY2(insert.exec(), qPrintable(insert.lastError().text()));
    }

    run(QStringLiteral("INSERT INTO document_page_revision_attachment"
                       " (id, page_revision_id, attachment_version_id, %1)"
                       " VALUES ('link-1', 'rev-page-1', 'ver-1', %2)")
            .arg(QStringLiteral("created_at, created_by, updated_at, updated_by,"
                                " is_deleted, origin_node, revision"),
                 audit));

    // A picture, which nothing in the rebuild touches but which would be a
    // quiet loss if it did.
    QSqlQuery image(connection);
    image.prepare(QStringLiteral(
        "INSERT INTO document_image (id, data, mime_type, created_at, created_by,"
        " updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES ('img-1', ?, 'image/png', '2026-01-01T00:00:00Z', 'SEED',"
        "         '2026-01-01T00:00:00Z', 'SEED', 0, 'OFFICE', 1)"));
    image.addBindValue(QByteArray("\x89PNG"));
    QVERIFY2(image.exec(), qPrintable(image.lastError().text()));
}

void TestDocumentLibraryMigration::runMigration016()
{
    QSqlDatabase connection = db();
    QString      error;
    QVERIFY2(runRemainingMigrations(connection, &error), qPrintable(error));
}

void TestDocumentLibraryMigration::everyRowSurvivesTheRebuild()
{
    // Counted before, so the assertions compare the database with itself
    // rather than with numbers written down in this file.
    const int spaces         = count(QStringLiteral("document_space"));
    const int pages          = count(QStringLiteral("document_page"));
    const int spaceRevisions = count(QStringLiteral("document_space_revision"));
    const int pageRevisions  = count(QStringLiteral("document_page_revision"));
    const int attachments    = count(QStringLiteral("document_attachment"));
    const int versions       = count(QStringLiteral("document_attachment_version"));
    const int links          = count(QStringLiteral("document_page_revision_attachment"));
    const int images         = count(QStringLiteral("document_image"));
    const int indexed        = count(QStringLiteral("document_revision_text"));

    runMigration016();

    QCOMPARE(count(QStringLiteral("document_space")), spaces);
    QCOMPARE(count(QStringLiteral("document_page")), pages);
    QCOMPARE(count(QStringLiteral("document_space_revision")), spaceRevisions);
    QCOMPARE(count(QStringLiteral("document_page_revision")), pageRevisions);
    QCOMPARE(count(QStringLiteral("document_attachment")), attachments);
    QCOMPARE(count(QStringLiteral("document_attachment_version")), versions);
    QCOMPARE(count(QStringLiteral("document_page_revision_attachment")), links);
    QCOMPARE(count(QStringLiteral("document_image")), images);
    QCOMPARE(count(QStringLiteral("document_revision_text")), indexed);

    // And the rebuilt table's own columns are the rows that were in it, not
    // defaults: §3.2 says same names, same kinds.
    QSqlQuery query(db());
    QVERIFY(query.exec(QStringLiteral(
        "SELECT name, kind, vessel_id, description, position, folder_id, created_by,"
        "       origin_node"
        " FROM document_space ORDER BY name")));

    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("Deck Manual"));
    QCOMPARE(query.value(1).toString(), QStringLiteral("MANUAL"));
    QVERIFY(query.value(2).isNull()); // a company document
    QCOMPARE(query.value(3).toString(), QStringLiteral("desc"));
    QCOMPARE(query.value(4).toInt(), 3);
    QVERIFY2(query.value(5).isNull(), "§3.2: at the top of the Company library");
    QCOMPARE(query.value(6).toString(), QStringLiteral("SEED"));
    QCOMPARE(query.value(7).toString(), QStringLiteral("OFFICE"));

    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("MV Test"));
    QCOMPARE(query.value(1).toString(), QStringLiteral("COLLECTION"));
    QCOMPARE(query.value(2).toString(), m_vesselId);
    QVERIFY2(query.value(5).isNull(), "§3.2: at the top of that vessel's library");

    // The withdrawal that was waiting is still waiting.
    QVERIFY(query.exec(QStringLiteral("SELECT withdraw_pending FROM document_page"
                                      " WHERE id = '%1'")
                           .arg(m_withdrawnId)));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);
}

void TestDocumentLibraryMigration::everyLinkStillResolves()
{
    runMigration016();

    // Each of 014's and 015's foreign keys followed back by hand. A count
    // that matches proves nothing was deleted; this proves nothing was
    // orphaned, which is the other way a rebuild goes wrong.
    const QList<QPair<QString, QString>> joins = {
        {QStringLiteral("page to document"),
         QStringLiteral("SELECT COUNT(*) FROM document_page p"
                        " JOIN document_space s ON s.id = p.space_id")},
        {QStringLiteral("manual revision to document"),
         QStringLiteral("SELECT COUNT(*) FROM document_space_revision r"
                        " JOIN document_space s ON s.id = r.space_id")},
        {QStringLiteral("page revision to page"),
         QStringLiteral("SELECT COUNT(*) FROM document_page_revision r"
                        " JOIN document_page p ON p.id = r.page_id")},
        {QStringLiteral("page revision to manual revision"),
         QStringLiteral("SELECT COUNT(*) FROM document_page_revision r"
                        " JOIN document_space_revision sr ON sr.id = r.space_revision_id")},
        {QStringLiteral("attachment to page"),
         QStringLiteral("SELECT COUNT(*) FROM document_attachment a"
                        " JOIN document_page p ON p.id = a.page_id")},
        {QStringLiteral("attachment version to attachment"),
         QStringLiteral("SELECT COUNT(*) FROM document_attachment_version v"
                        " JOIN document_attachment a ON a.id = v.attachment_id")},
        {QStringLiteral("published attachment to both ends"),
         QStringLiteral("SELECT COUNT(*) FROM document_page_revision_attachment l"
                        " JOIN document_page_revision r ON r.id = l.page_revision_id"
                        " JOIN document_attachment_version v"
                        "   ON v.id = l.attachment_version_id")},
    };

    const QList<int> expected = {2, 1, 1, 1, 1, 2, 1};

    for (int i = 0; i < joins.size(); ++i) {
        QSqlQuery query(db());
        QVERIFY2(query.exec(joins.at(i).second), qPrintable(query.lastError().text()));
        QVERIFY(query.next());
        QVERIFY2(query.value(0).toInt() == expected.at(i), qPrintable(joins.at(i).first));
    }

    // The attachment bytes themselves, which are the only thing in the module
    // that cannot be reconstructed from anywhere else.
    QSqlQuery blob(db());
    QVERIFY(blob.exec(QStringLiteral("SELECT data FROM document_attachment_version"
                                     " WHERE id = 'ver-2'")));
    QVERIFY(blob.next());
    QCOMPARE(blob.value(0).toByteArray(), QByteArray("file bytes 2"));
}

void TestDocumentLibraryMigration::foreignKeyCheckIsCleanAndKeysAreBackOn()
{
    runMigration016();

    QSqlQuery check(db());
    QVERIFY(check.exec(QStringLiteral("PRAGMA foreign_key_check")));
    QVERIFY2(!check.next(), "§3.1: no broken references anywhere in the database");

    // The mode turned foreign keys off to do its work. A migration that left
    // them off would disable them for the rest of the program's run.
    QSqlQuery pragma(db());
    QVERIFY(pragma.exec(QStringLiteral("PRAGMA foreign_keys")));
    QVERIFY(pragma.next());
    QCOMPARE(pragma.value(0).toInt(), 1);
}

void TestDocumentLibraryMigration::aVesselLibraryMayNowHoldManyDocuments()
{
    runMigration016();

    // The UNIQUE on vessel_id is what used to make this impossible, and
    // removing it is half of why the table had to be rebuilt (§3).
    QSqlQuery insert(db());
    insert.prepare(QStringLiteral(
        "INSERT INTO document_space"
        " (id, name, kind, vessel_id, position, created_at, created_by, updated_at,"
        "  updated_by, is_deleted, origin_node, revision)"
        " VALUES ('second', 'SOPEP', 'FILE', ?, 1, '2026-01-01T00:00:00Z', 'SEED',"
        "         '2026-01-01T00:00:00Z', 'SEED', 0, 'OFFICE', 1)"));
    insert.addBindValue(m_vesselId);

    QVERIFY2(insert.exec(), qPrintable(insert.lastError().text()));
    QCOMPARE(count(QStringLiteral("document_space")), 3);
}

void TestDocumentLibraryMigration::fileIsAnAcceptedKind()
{
    runMigration016();

    const auto insertWithKind = [this](const QString& id, const QString& kind) {
        QSqlQuery insert(db());
        insert.prepare(QStringLiteral(
            "INSERT INTO document_space"
            " (id, name, kind, vessel_id, position, created_at, created_by, updated_at,"
            "  updated_by, is_deleted, origin_node, revision)"
            " VALUES (?, 'A plan', ?, NULL, 0, '2026-01-01T00:00:00Z', 'SEED',"
            "         '2026-01-01T00:00:00Z', 'SEED', 0, 'OFFICE', 1)"));
        insert.addBindValue(id);
        insert.addBindValue(kind);
        return insert.exec();
    };

    QVERIFY(insertWithKind(QStringLiteral("f1"), QStringLiteral("FILE")));

    // And the CHECK is still a backstop rather than having been dropped: a
    // kind that is not one of the three is still refused.
    QVERIFY2(!insertWithKind(QStringLiteral("f2"), QStringLiteral("SPACE")),
             "the widened CHECK must still refuse a kind that is not one of the three");
}

void TestDocumentLibraryMigration::theNewTablesAreThere()
{
    runMigration016();
    QSqlDatabase connection = db();

    QVERIFY(tableExists(connection, QStringLiteral("document_folder")));
    QVERIFY(tableExists(connection, QStringLiteral("document_standard_folder")));
    QVERIFY(tableExists(connection, QStringLiteral("document_file_version")));

    // The standard structure is not seeded by the migration — code does it,
    // where the installation's node id is known.
    QCOMPARE(count(QStringLiteral("document_standard_folder")), 0);

    // A File document's published revision names the version it published.
    QSqlQuery query(connection);
    QVERIFY2(query.exec(QStringLiteral("SELECT file_version_id FROM document_space_revision")),
             qPrintable(query.lastError().text()));
    QVERIFY(query.next());
    QVERIFY2(query.value(0).isNull(), "a manual's revision names no file version");
}

void TestDocumentLibraryMigration::withoutTheRebuildModeMigration016Fails()
{
    // Why 016 carries the marker at all. The same file, with only its first
    // line taken off, run the ordinary way: DROP TABLE document_space with
    // foreign keys on performs an implicit DELETE FROM first, and that breaks
    // every document_page row pointing at it.
    //
    // Proving this here rather than only in tst_MigrationRunner, because a
    // marker is one line and a line is easy to lose in an edit — this test
    // fails if it ever goes missing.
    QTemporaryDir folder;
    QVERIFY(folder.isValid());

    const QDir source(QStringLiteral(":/migrations"));
    for (const QString& name : source.entryList({QStringLiteral("*.sql")}, QDir::Files)) {
        if (name.left(3).toInt() != 16) {
            continue;
        }
        QFile original(source.filePath(name));
        QVERIFY(original.open(QIODevice::ReadOnly | QIODevice::Text));
        QString sql = QString::fromUtf8(original.readAll());
        original.close();

        QVERIFY2(sql.contains(MigrationRunner::tableRebuildMarker()),
                 "migration 016 must ask for the table-rebuild mode");
        sql.remove(MigrationRunner::tableRebuildMarker());

        QFile stripped(folder.filePath(name));
        QVERIFY(stripped.open(QIODevice::WriteOnly | QIODevice::Text));
        stripped.write(sql.toUtf8());
        stripped.close();
    }

    QSqlDatabase    connection = db();
    MigrationRunner runner(connection, folder.path());

    QVERIFY2(!runner.run(), "016 on the plain path must fail rather than lose rows");
    QVERIFY(runner.errorString().contains(QStringLiteral("rolled back")));

    // And nothing of it remains: the old table is still the old table.
    QCOMPARE(count(QStringLiteral("document_space")), 2);
    QCOMPARE(count(QStringLiteral("document_page")), 2);
    QVERIFY(!tableExists(connection, QStringLiteral("document_folder")));
}

QTEST_MAIN(TestDocumentLibraryMigration)
#include "tst_DocumentLibraryMigration.moc"
