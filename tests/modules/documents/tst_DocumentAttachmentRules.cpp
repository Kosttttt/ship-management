#include "DocumentAttachmentTestSupport.h"

#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;
using namespace DocumentAttachmentTestSupport;

// What attaching a file refuses, and why
// (document-attachments-search-spec.md §1.3, §1.5).
//
// Split from tst_DocumentAttachments, which reached 406 lines, along a seam
// the spec draws itself: that suite is the draft → publish story, and this
// one is the three refusals — too big, empty, and not this installation's to
// change. A refusal that stops working is as serious as a rule that stops
// working, so they are worth finding in a file of their own.
class TestDocumentAttachmentRules : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void aFileOverTheLimitIsRefusedBeforeAnythingIsWritten();
    void anEmptyFileIsRefused();
    void aVesselCannotChangeACompanySpacesFiles();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString m_connectionName;
};

void TestDocumentAttachmentRules::init()
{
    m_connectionName = QStringLiteral("docattrules_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentAttachmentRules::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentAttachmentRules::aFileOverTheLimitIsRefusedBeforeAnythingIsWritten()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    // One byte over, so the boundary itself is tested rather than something
    // comfortably past it.
    const QByteArray tooBig(DocumentAttachmentLimits::kMaxBytes + 1, 'x');
    QVERIFY(!s.attachments.add(page.pageId, QStringLiteral("Huge_drawing.pdf"), QString(),
                               tooBig, QString(), nullptr));

    // §1.3's words, including what to do instead.
    const QString refusal = s.attachments.errorString();
    QVERIFY2(refusal.contains(QStringLiteral("25.0 MB")), qPrintable(refusal));
    QVERIFY2(refusal.contains(QStringLiteral("kept outside the program")), qPrintable(refusal));

    // **Nothing half-stored**: no attachment row, no version, no blob.
    QCOMPARE(rowCountOf(s.db, QStringLiteral("document_attachment")), 0);
    QCOMPARE(rowCountOf(s.db, QStringLiteral("document_attachment_version")), 0);

    // And exactly at the limit is allowed.
    const QByteArray justFits(DocumentAttachmentLimits::kMaxBytes, 'x');
    QVERIFY2(s.attachments.add(page.pageId, QStringLiteral("Big_drawing.pdf"), QString(),
                               justFits, QString(), nullptr),
             qPrintable(s.attachments.errorString()));
}

void TestDocumentAttachmentRules::anEmptyFileIsRefused()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    QVERIFY(!s.attachments.add(page.pageId, QStringLiteral("Empty.docx"), QString(),
                               QByteArray(), QString(), nullptr));
    QVERIFY2(s.attachments.errorString().contains(QStringLiteral("empty")),
             qPrintable(s.attachments.errorString()));
    QCOMPARE(rowCountOf(s.db, QStringLiteral("document_attachment")), 0);
}

void TestDocumentAttachmentRules::aVesselCannotChangeACompanySpacesFiles()
{
    // §1.5: Open and Save as… work on a company space aboard; Add, Upload
    // and Remove do not, and the repository is what refuses them.
    QSqlDatabase db = database();
    QVERIFY(!seedVessel(db, QStringLiteral("vessel-1"), QStringLiteral("V TRE"),
                        QStringLiteral("9123456"))
                 .isEmpty());

    QString attachmentId;
    QString pageId;
    {
        Stack         office(db, officeContext());
        PublishedPage page;
        QVERIFY(makePublishedCollectionPage(office, QStringLiteral("Fleet Circulars"),
                                            QStringLiteral("Circular 01"), &page));
        pageId = page.pageId;
        QVERIFY(office.attachments.add(pageId, QStringLiteral("Form.docx"), QString(),
                                       fileOf(QStringLiteral("company")), QString(),
                                       &attachmentId));
        QVERIFY(office.publisher.publishPage(pageId, QString(), anyControl(office)));
    }

    Stack ship(db, vesselContext(QStringLiteral("vessel-1"), QStringLiteral("9123456")));

    // Readable: the list and the bytes are both there, which is what Open
    // and Save as… need.
    QList<DocumentAttachment> onBoard;
    QVERIFY(ship.attachments.listForPage(pageId, &onBoard));
    QCOMPARE(onBoard.size(), 1);

    QByteArray bytes;
    QVERIFY2(ship.versions.data(onBoard.first().latest.id, &bytes),
             "a vessel may open a company form");
    QVERIFY(bytes.startsWith("company"));

    // Not writable, any of the three ways.
    QVERIFY(!ship.attachments.add(pageId, QStringLiteral("Ship_form.docx"), QString(),
                                  fileOf(QStringLiteral("ship")), QString(), nullptr));
    QVERIFY(!ship.attachments.addVersion(attachmentId, QStringLiteral("Form.docx"),
                                         fileOf(QStringLiteral("ship v2")), QString(),
                                         QString(), nullptr));
    QVERIFY(!ship.attachmentRemovals.setRemovePending(attachmentId, true));

    // And nothing was written by any of them.
    QCOMPARE(rowCountOf(db, QStringLiteral("document_attachment")), 1);
    QCOMPARE(rowCountOf(db, QStringLiteral("document_attachment_version")), 1);
    QVERIFY(ship.attachments.listForPage(pageId, &onBoard));
    QVERIFY(!onBoard.first().removePending);
}

QTEST_MAIN(TestDocumentAttachmentRules)
#include "tst_DocumentAttachmentRules.moc"
