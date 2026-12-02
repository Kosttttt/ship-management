#include "DocumentAttachmentTestSupport.h"

#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;
using namespace DocumentAttachmentTestSupport;

// The search **index** — whether FTS5 is really there, and whether the index
// stays complete (document-attachments-search-spec.md §2.3).
//
// Split from tst_DocumentSearch, which reached 407 lines, along the same seam
// the production code was split on: that suite asks what a search finds, and
// this one asks whether the thing it searches is in order.
class TestDocumentSearchIndex : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theBundledSqliteReallyHasFts5();
    void plainTextIsFilledInForRevisionsPublishedBeforeTheMigration();
    void theIndexRepairsItselfIfARowGoesMissing();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString m_connectionName;
};

namespace {

// One published page, which is all these cases need something to index.
QString publishPage(Stack& s, const QString& spaceId, const QString& title,
                    const QString& text)
{
    QString pageId;
    if (!s.pages.create(spaceId, QString(), title, &pageId)) {
        return QString();
    }
    if (!s.pages.saveDraft(pageId, title, paragraph(text))) {
        return QString();
    }
    if (!s.publisher.publishPage(pageId, QString())) {
        return QString();
    }
    return pageId;
}

bool foundPage(const QList<DocumentSearchQuery::Hit>& hits, const QString& pageId)
{
    for (const DocumentSearchQuery::Hit& hit : hits) {
        if (hit.kind == DocumentSearchQuery::Hit::Kind::Page && hit.pageId == pageId) {
            return true;
        }
    }
    return false;
}

} // namespace

void TestDocumentSearchIndex::init()
{
    m_connectionName = QStringLiteral("docsearchidx_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentSearchIndex::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentSearchIndex::theBundledSqliteReallyHasFts5()
{
    // §2.3 says to check this with a real CREATE VIRTUAL TABLE rather than
    // assume it, because the SQLite in the Qt driver is built by somebody
    // else and could change. The whole search design rests on the answer, so
    // the answer is a test: if a future Qt drops FTS5, this fails here with
    // the reason rather than failing on a developer's search box.
    QSqlDatabase db = database();

    QSqlQuery create(db);
    QVERIFY2(create.exec(QStringLiteral("CREATE VIRTUAL TABLE probe USING fts5(body)")),
             qPrintable(create.lastError().text()));

    QSqlQuery insert(db);
    insert.prepare(QStringLiteral("INSERT INTO probe (body) VALUES (?)"));
    insert.addBindValue(QStringLiteral("drills shall be carried out once a month"));
    QVERIFY2(insert.exec(), qPrintable(insert.lastError().text()));

    // Two words, both required, which is what §2.2 asks of a query.
    QSqlQuery match(db);
    match.prepare(QStringLiteral("SELECT COUNT(*) FROM probe WHERE probe MATCH ?"));
    match.addBindValue(QStringLiteral("\"drills\"* AND \"month\"*"));
    QVERIFY2(match.exec() && match.next(), qPrintable(match.lastError().text()));
    QCOMPARE(match.value(0).toInt(), 1);

    // And the migration's own index table is there, created the same way.
    QVERIFY(tableExists(db, QStringLiteral("document_revision_text")));
}

void TestDocumentSearchIndex::plainTextIsFilledInForRevisionsPublishedBeforeTheMigration()
{
    // §2.3: existing revisions are filled in once, by code, at the first
    // start after the migration. Arranged by clearing what publishing wrote,
    // which is exactly the state a database upgraded from 014 is in.
    Stack   s(database(), officeContext());
    QString spaceId;
    QVERIFY(s.spaces.createCompanySpace(QStringLiteral("SMS Manual"), SpaceKind::Collection,
                                        QString(), &spaceId));
    const QString pageId =
        publishPage(s, spaceId, QStringLiteral("Chapter 5"),
                    QStringLiteral("Drills shall be carried out once a month."));
    QVERIFY(!pageId.isEmpty());

    QSqlQuery clear(s.db);
    QVERIFY(clear.exec(QStringLiteral("UPDATE document_page_revision SET plain_text = NULL")));
    QVERIFY(clear.exec(QStringLiteral("DELETE FROM document_revision_text")));

    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY(s.search.run(QStringLiteral("month"), &hits));
    QVERIFY2(hits.isEmpty(), "nothing is indexed yet, which is the state to fix");

    int filledIn = 0;
    QVERIFY2(s.searchIndex.fillInMissing(&filledIn), qPrintable(s.search.errorString()));
    QCOMPARE(filledIn, 1);

    QVERIFY(s.search.run(QStringLiteral("month"), &hits));
    QVERIFY(foundPage(hits, pageId));

    // And doing it again finds nothing to do, cheaply — it runs at every
    // start.
    QVERIFY(s.searchIndex.fillInMissing(&filledIn));
    QCOMPARE(filledIn, 0);
}

void TestDocumentSearchIndex::theIndexRepairsItselfIfARowGoesMissing()
{
    // The reason it is safe to have an index at all: it holds no fact of its
    // own, so a missing row is repaired from the revision it belongs to —
    // at the next start, without anybody being asked.
    Stack   s(database(), officeContext());
    QString spaceId;
    QVERIFY(s.spaces.createCompanySpace(QStringLiteral("SMS Manual"), SpaceKind::Collection,
                                        QString(), &spaceId));
    const QString pageId = publishPage(s, spaceId, QStringLiteral("Chapter 5"),
                                       QStringLiteral("Lifeboat lowering drill."));
    QVERIFY(!pageId.isEmpty());

    // The plain text stays; only the index row goes.
    QSqlQuery drop(s.db);
    QVERIFY(drop.exec(QStringLiteral("DELETE FROM document_revision_text")));

    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY(s.search.run(QStringLiteral("lifeboat"), &hits));
    QVERIFY(hits.isEmpty());

    int filledIn = 0;
    QVERIFY(s.searchIndex.fillInMissing(&filledIn));
    QCOMPARE(filledIn, 1);

    QVERIFY(s.search.run(QStringLiteral("lifeboat"), &hits));
    QVERIFY(foundPage(hits, pageId));
}

QTEST_MAIN(TestDocumentSearchIndex)
#include "tst_DocumentSearchIndex.moc"
