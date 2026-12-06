#include "DocumentAttachmentTestSupport.h"

#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;
using namespace DocumentAttachmentTestSupport;
using HitKind = DocumentSearchQuery::Hit::Kind;

// What a search finds (document-attachments-search-spec.md §2.1, §2.2).
//
// Whether FTS5 is really there, and whether the index is complete, are
// questions about the index rather than about searching, and live in
// tst_DocumentSearchIndex.
class TestDocumentSearch : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §2.2
    void aPageIsFoundByItsTitle();
    void aPageIsFoundByItsPublishedText();
    void draftTextIsNotSearchedButItsTitleIs();
    void anAttachmentIsFoundByItsNameAndDescription();
    void everyWordMustAppear();
    void searchIsCaseInsensitive();
    void oneLetterFindsNothing();

    // §2.1 — and §4.3, which search must not quietly undo
    void aVesselNeverFindsAnotherVesselsPage();

    // document-control-register-spec.md §3.8
    void aDocumentIsFoundByItsNumber();
    void aHitCarriesTheDocumentsNumber();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString m_connectionName;
};

namespace {

// A space with one published page, for the cases that only need something to
// find.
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
    if (!s.publisher.publishPage(pageId, QString(), anyControl(s))) {
        return QString();
    }
    return pageId;
}

bool foundPage(const QList<DocumentSearchQuery::Hit>& hits, const QString& pageId)
{
    for (const DocumentSearchQuery::Hit& hit : hits) {
        if (hit.kind == HitKind::Page && hit.pageId == pageId) {
            return true;
        }
    }
    return false;
}

} // namespace

void TestDocumentSearch::init()
{
    m_connectionName = QStringLiteral("docsearch_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentSearch::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentSearch::aPageIsFoundByItsTitle()
{
    Stack   s(database(), officeContext());
    QString spaceId;
    QVERIFY(addDocument(s, QStringLiteral("SMS Manual"), SpaceKind::Collection, &spaceId));
    const QString pageId = publishPage(s, spaceId, QStringLiteral("5.2 Fire Drills"),
                                       QStringLiteral("Nothing about the word here."));
    QVERIFY(!pageId.isEmpty());

    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY2(s.search.run(QStringLiteral("fire"), &hits), qPrintable(s.search.errorString()));
    QVERIFY(foundPage(hits, pageId));
    QCOMPARE(hits.first().title, QStringLiteral("5.2 Fire Drills"));
}

void TestDocumentSearch::aPageIsFoundByItsPublishedText()
{
    Stack   s(database(), officeContext());
    QString spaceId;
    QVERIFY(addDocument(s, QStringLiteral("SMS Manual"), SpaceKind::Collection, &spaceId));
    const QString pageId =
        publishPage(s, spaceId, QStringLiteral("Chapter 5"),
                    QStringLiteral("Drills shall be carried out at least once a month."));
    QVERIFY(!pageId.isEmpty());

    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY(s.search.run(QStringLiteral("month"), &hits));
    QCOMPARE(hits.size(), 1);
    QVERIFY(foundPage(hits, pageId));

    // §2.1's second line: a few words either side of the match, so a result
    // says why it is one.
    QVERIFY2(hits.first().extract.contains(QStringLiteral("once a month")),
             qPrintable(hits.first().extract));

    // The HTML is not searched: a page whose only "p" is its paragraph tag is
    // not a page about the letter p (§2.3).
    QVERIFY(s.search.run(QStringLiteral("p"), &hits));
    QVERIFY(hits.isEmpty());
}

void TestDocumentSearch::draftTextIsNotSearchedButItsTitleIs()
{
    // §2.2: unpublished draft text is not the document yet. A draft-only page
    // is still found by its title, because a title is how somebody looks for
    // a page they are in the middle of writing.
    Stack   s(database(), officeContext());
    QString spaceId;
    QVERIFY(addDocument(s, QStringLiteral("SMS Manual"), SpaceKind::Collection, &spaceId));

    QString pageId;
    QVERIFY(s.pages.create(spaceId, QString(), QStringLiteral("Towing Operations"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("Towing Operations"),
                              paragraph(QStringLiteral("The bollard must be inspected."))));

    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY(s.search.run(QStringLiteral("bollard"), &hits));
    QVERIFY2(hits.isEmpty(), "draft text is not the document yet");

    QVERIFY(s.search.run(QStringLiteral("towing"), &hits));
    QVERIFY(foundPage(hits, pageId));

    // Once published, the words are findable.
    QVERIFY(s.publisher.publishPage(pageId, QString(), anyControl(s)));
    QVERIFY(s.search.run(QStringLiteral("bollard"), &hits));
    QVERIFY(foundPage(hits, pageId));
}

void TestDocumentSearch::anAttachmentIsFoundByItsNameAndDescription()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("SMS Manual"),
                                        QStringLiteral("Chapter 5"), &page));
    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Fire_drill_form.docx"),
                              QStringLiteral("Record of the monthly muster"),
                              fileOf(QStringLiteral("form")), QString(), nullptr));

    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY(s.search.run(QStringLiteral("drill"), &hits));
    QCOMPARE(hits.size(), 1);
    QCOMPARE(hits.first().kind, HitKind::Attachment);
    QCOMPARE(hits.first().title, QStringLiteral("Fire_drill_form.docx"));
    QCOMPARE(hits.first().pageId, page.pageId);

    // By its description too (§2.2).
    QVERIFY(s.search.run(QStringLiteral("muster"), &hits));
    QCOMPARE(hits.size(), 1);
    QCOMPARE(hits.first().kind, HitKind::Attachment);

    // And an attachment is found even before the page is published with it:
    // a file is on the page as soon as it is attached, whatever the published
    // set says.
    bool changed = false;
    QVERIFY(s.attachments.pageHasUnpublishedChanges(page.pageId, &changed));
    QVERIFY(changed);
}

void TestDocumentSearch::everyWordMustAppear()
{
    Stack   s(database(), officeContext());
    QString spaceId;
    QVERIFY(addDocument(s, QStringLiteral("SMS Manual"), SpaceKind::Collection, &spaceId));
    const QString both =
        publishPage(s, spaceId, QStringLiteral("Chapter 5"),
                    QStringLiteral("Fire drills are held every month in port."));
    const QString one = publishPage(s, spaceId, QStringLiteral("Chapter 6"),
                                    QStringLiteral("Towing drills are held at sea."));
    QVERIFY(!both.isEmpty());
    QVERIFY(!one.isEmpty());

    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY(s.search.run(QStringLiteral("drills month"), &hits));
    QCOMPARE(hits.size(), 1);
    QVERIFY(foundPage(hits, both));
    QVERIFY(!foundPage(hits, one));
}

void TestDocumentSearch::searchIsCaseInsensitive()
{
    Stack   s(database(), officeContext());
    QString spaceId;
    QVERIFY(addDocument(s, QStringLiteral("SMS Manual"), SpaceKind::Collection, &spaceId));
    const QString pageId =
        publishPage(s, spaceId, QStringLiteral("Enclosed Space Entry"),
                    QStringLiteral("A PERMIT is required before entry."));
    QVERIFY(!pageId.isEmpty());

    for (const QString& query : {QStringLiteral("permit"), QStringLiteral("PERMIT"),
                                 QStringLiteral("Permit"), QStringLiteral("eNcLoSeD")}) {
        QList<DocumentSearchQuery::Hit> hits;
        QVERIFY(s.search.run(query, &hits));
        QVERIFY2(foundPage(hits, pageId), qPrintable(query));
    }
}

void TestDocumentSearch::oneLetterFindsNothing()
{
    // §2.1: at least two characters. One letter would list the whole fleet's
    // manuals, which is not a search result.
    Stack   s(database(), officeContext());
    QString spaceId;
    QVERIFY(addDocument(s, QStringLiteral("SMS Manual"), SpaceKind::Collection, &spaceId));
    QVERIFY(!publishPage(s, spaceId, QStringLiteral("Anchoring"),
                         QStringLiteral("Let go the anchor."))
                 .isEmpty());

    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY(s.search.run(QStringLiteral("a"), &hits));
    QVERIFY(hits.isEmpty());
    QVERIFY(s.search.run(QStringLiteral("  "), &hits));
    QVERIFY(hits.isEmpty());

    QVERIFY(s.search.run(QStringLiteral("an"), &hits));
    QVERIFY(!hits.isEmpty());
}

void TestDocumentSearch::aVesselNeverFindsAnotherVesselsPage()
{
    QSqlDatabase db = database();
    QVERIFY(!seedVessel(db, QStringLiteral("vessel-1"), QStringLiteral("V TRE"),
                        QStringLiteral("9123456"))
                 .isEmpty());
    QVERIFY(!seedVessel(db, QStringLiteral("vessel-2"), QStringLiteral("V DUE"),
                        QStringLiteral("9654321"))
                 .isEmpty());

    QString otherPage;
    QString companyPage;
    {
        Stack   office(db, officeContext());
        QString otherSpace;
        // Straight into the other vessel's library (§3.2 of
        // document-library-spec.md), rather than a company document
        // reassigned by hand.
        QVERIFY(addDocumentIn(office, QStringLiteral("vessel-2"), QString(),
                              QStringLiteral("V DUE pages"), SpaceKind::Collection,
                              &otherSpace));

        otherPage = publishPage(office, otherSpace, QStringLiteral("Night orders"),
                                QStringLiteral("Call the master at any time."));
        QVERIFY(!otherPage.isEmpty());

        QString companySpace;
        QVERIFY(addDocument(office, QStringLiteral("Fleet Circulars"), SpaceKind::Collection, &companySpace));
        companyPage = publishPage(office, companySpace, QStringLiteral("Circular 01"),
                                  QStringLiteral("Call the office at any time."));
        QVERIFY(!companyPage.isEmpty());
    }

    // The office finds both.
    {
        Stack                           office(db, officeContext());
        QList<DocumentSearchQuery::Hit> hits;
        QVERIFY(office.search.run(QStringLiteral("call"), &hits));
        QCOMPARE(hits.size(), 2);
    }

    // Vessel 1 finds the company circular and **not** the other vessel's
    // page — the same rule as everywhere else, asked of the space repository
    // rather than written out again here (§2.1).
    Stack                           ship(db, vesselContext(QStringLiteral("vessel-1"),
                                                           QStringLiteral("9123456")));
    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY(ship.search.run(QStringLiteral("call"), &hits));
    QCOMPARE(hits.size(), 1);
    QVERIFY(foundPage(hits, companyPage));
    QVERIFY2(!foundPage(hits, otherPage), "a vessel never finds another vessel's page");

    // Nor by a word that is only in the other vessel's page.
    QVERIFY(ship.search.run(QStringLiteral("master"), &hits));
    QVERIFY(hits.isEmpty());
}

void TestDocumentSearch::aDocumentIsFoundByItsNumber()
{
    Stack   s(database(), officeContext());
    QString spaceId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Collection, &spaceId));

    DocumentControlWrites::Properties properties;
    properties.documentNumber = QStringLiteral("SMS-DM-02");
    QVERIFY2(s.controlWrites.saveProperties(spaceId, properties),
             qPrintable(s.controlWrites.errorString()));

    // document-control-register-spec.md §3.8: the number is how the office
    // refers to a document on the telephone, so it is how the box has to find
    // it. There is no page to open — the hit is the document itself.
    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY(s.search.run(QStringLiteral("SMS-DM-02"), &hits));
    QCOMPARE(hits.size(), 1);
    QCOMPARE(hits.first().kind, HitKind::Document);
    QCOMPARE(hits.first().spaceId, spaceId);
    QVERIFY(hits.first().pageId.isEmpty());
    QCOMPARE(hits.first().title, QStringLiteral("Deck Manual"));

    // Part of the number is enough, and the case does not matter: nobody
    // types a document number the way the register prints it.
    QVERIFY(s.search.run(QStringLiteral("dm-02"), &hits));
    QCOMPARE(hits.size(), 1);
    QCOMPARE(hits.first().spaceId, spaceId);

    // And a number nothing carries finds nothing.
    QVERIFY(s.search.run(QStringLiteral("SMS-EN-99"), &hits));
    QVERIFY(hits.isEmpty());
}

void TestDocumentSearch::aHitCarriesTheDocumentsNumber()
{
    Stack   s(database(), officeContext());
    QString spaceId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Collection, &spaceId));

    DocumentControlWrites::Properties properties;
    properties.documentNumber = QStringLiteral("SMS-DM-02");
    QVERIFY(s.controlWrites.saveProperties(spaceId, properties));

    const QString pageId = publishPage(s, spaceId, QStringLiteral("5.2 Fire Drills"),
                                       QStringLiteral("Weekly drills."));
    QVERIFY(!pageId.isEmpty());

    // §3.8: "its results show the number before the title". A page found by
    // its own words still says which document it is in, which is the thing
    // that tells two similarly named chapters apart.
    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY(s.search.run(QStringLiteral("drills"), &hits));
    QVERIFY(!hits.isEmpty());
    QVERIFY(foundPage(hits, pageId));
    for (const DocumentSearchQuery::Hit& hit : hits) {
        QCOMPARE(hit.documentNumber, QStringLiteral("SMS-DM-02"));
    }
}

QTEST_MAIN(TestDocumentSearch)
#include "tst_DocumentSearch.moc"
