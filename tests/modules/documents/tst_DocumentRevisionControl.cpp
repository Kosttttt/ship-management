#include "DocumentHistoryTestSupport.h"

#include "modules/documents/domain/DocumentRevisionLine.h"

#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// §3.2: **every new revision says why it was issued and when it takes
// effect** (document-control-register-spec.md §3.2, §8, §9).
//
// The refusal is tested in the *service*, not in a dialog, because that is
// where §8 puts it: three publish paths exist — a Collection page, a whole
// manual, a File document — and a check in each dialog would be three checks,
// one of which a later screen forgets.
class TestDocumentRevisionControl : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // The domain's own answer, which all three publishers ask.
    void anIncompleteRevisionLineIsRefusedWithAReason();
    void aCompleteRevisionLineIsAccepted();

    // The three publish paths.
    void publishingAPageIsRefusedWithoutAChangeType();
    void publishingAPageIsRefusedWithoutAnEffectiveDate();
    void publishingAManualIsRefusedWithoutAChangeType();
    void publishingAFileDocumentIsRefusedWithoutAChangeType();
    void aRefusedPublishWritesNothing();

    // What is stored, and how it reads.
    void theEffectiveDateIsStoredOnAPageRevision();
    void theEffectiveDateIsStoredOnAManualRevision();
    void theChangeTypeIsStoredAndNamedInTheRegister();
    void aFutureEffectiveDateReadsAsTakesEffect();
    void todaysEffectiveDateReadsAsEffective();
    void theRevisionLineReadsTheSameWherever();
    void aRevisionPublishedBeforeThisStepHasNeither();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString m_connectionName;
};

void TestDocumentRevisionControl::init()
{
    m_connectionName = QStringLiteral("revctl_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentRevisionControl::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentRevisionControl::anIncompleteRevisionLineIsRefusedWithAReason()
{
    DocumentRevisionControl nothing;
    QVERIFY(!nothing.isComplete());
    QVERIFY(!revisionControlRefusal(nothing).isEmpty());

    DocumentRevisionControl dateOnly;
    dateOnly.effectiveDate = QDate(2027, 3, 15);
    QVERIFY(!dateOnly.isComplete());
    QVERIFY2(!revisionControlRefusal(dateOnly).isEmpty(),
             "§3.2: half a revision line is not a revision line");

    DocumentRevisionControl typeOnly;
    typeOnly.changeTypeId = QStringLiteral("some-type");
    QVERIFY(!typeOnly.isComplete());
    QVERIFY(!revisionControlRefusal(typeOnly).isEmpty());
}

void TestDocumentRevisionControl::aCompleteRevisionLineIsAccepted()
{
    DocumentRevisionControl control;
    control.changeTypeId  = QStringLiteral("some-type");
    control.effectiveDate = QDate(2027, 3, 15);
    QVERIFY(control.isComplete());
    QCOMPARE(revisionControlRefusal(control), QString());
}

void TestDocumentRevisionControl::publishingAPageIsRefusedWithoutAChangeType()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("Circular 01"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("Circular 01"),
                              paragraph(QStringLiteral("First issue"))));

    DocumentRevisionControl control;
    control.effectiveDate = QDate::currentDate();

    QVERIFY2(!s.publisher.publishPage(pageId, QStringLiteral("First issue"), control),
             "§3.2: a revision must say why it was issued");
    QVERIFY(!s.publisher.errorString().isEmpty());
}

void TestDocumentRevisionControl::publishingAPageIsRefusedWithoutAnEffectiveDate()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("Circular 01"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("Circular 01"),
                              paragraph(QStringLiteral("First issue"))));

    DocumentRevisionControl control = anyControl(s);
    control.effectiveDate           = QDate(); // nothing chosen

    QVERIFY2(!s.publisher.publishPage(pageId, QStringLiteral("First issue"), control),
             "§3.2: a revision must say when it takes effect");
}

void TestDocumentRevisionControl::publishingAManualIsRefusedWithoutAChangeType()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("1 Mooring"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("1 Mooring"),
                              paragraph(QStringLiteral("Make fast"))));

    DocumentRevisionControl control;
    control.effectiveDate = QDate::currentDate();

    QVERIFY(!s.publisher.publishManual(documentId, QStringLiteral("First issue"), control));
}

void TestDocumentRevisionControl::publishingAFileDocumentIsRefusedWithoutAChangeType()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("GA Plan"), SpaceKind::File, &documentId));
    QVERIFY(s.filePublisher.upload(documentId, QStringLiteral("ga.pdf"),
                                   QByteArrayLiteral("%PDF-1.4"),
                                   QStringLiteral("application/pdf"), QString(), QString()));

    DocumentRevisionControl control;
    control.effectiveDate = QDate::currentDate();

    QVERIFY2(!s.filePublisher.publish(documentId, QStringLiteral("As built"), control),
             "§8: the third publish path is checked in the service too");
    QVERIFY(!s.filePublisher.errorString().isEmpty());
}

void TestDocumentRevisionControl::aRefusedPublishWritesNothing()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("1 Mooring"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("1 Mooring"),
                              paragraph(QStringLiteral("Make fast"))));

    QVERIFY(!s.publisher.publishManual(documentId, QStringLiteral("First issue"),
                                       DocumentRevisionControl()));

    // Nothing published, and the draft is still a draft waiting to be: a
    // refusal that had cleared the draft would have lost the office's work.
    QList<DocumentSpaceRevision> revisions;
    QVERIFY(s.history.listSpaceRevisions(documentId, &revisions));
    QCOMPARE(revisions.size(), 0);

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    QVERIFY(page.has_value());
    QCOMPARE(page->draftTitle, QStringLiteral("1 Mooring"));
}

void TestDocumentRevisionControl::theEffectiveDateIsStoredOnAPageRevision()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("Circular 01"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("Circular 01"),
                              paragraph(QStringLiteral("First issue"))));

    DocumentRevisionControl control = anyControl(s);
    control.effectiveDate           = QDate(2027, 3, 15);
    QVERIFY2(s.publisher.publishPage(pageId, QStringLiteral("First issue"), control),
             qPrintable(s.publisher.errorString()));

    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(pageId, &history));
    QCOMPARE(history.size(), 1);

    // A calendar date, timezone-free, read back exactly as it was chosen
    // (CLAUDE.md §6.3): a revision takes effect on a day, not at an instant.
    QCOMPARE(history.at(0).revision.effectiveDate, QDate(2027, 3, 15));
    QCOMPARE(history.at(0).revision.changeTypeId, control.changeTypeId);
}

void TestDocumentRevisionControl::theEffectiveDateIsStoredOnAManualRevision()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("1 Mooring"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("1 Mooring"),
                              paragraph(QStringLiteral("Make fast"))));

    DocumentRevisionControl control = anyControl(s);
    control.effectiveDate           = QDate(2027, 1, 1);
    QVERIFY2(s.publisher.publishManual(documentId, QStringLiteral("First issue"), control),
             qPrintable(s.publisher.errorString()));

    QList<DocumentSpaceRevision> revisions;
    QVERIFY(s.history.listSpaceRevisions(documentId, &revisions));
    QCOMPARE(revisions.size(), 1);
    QCOMPARE(revisions.at(0).effectiveDate, QDate(2027, 1, 1));
    QCOMPARE(revisions.at(0).changeTypeId, control.changeTypeId);
}

void TestDocumentRevisionControl::theChangeTypeIsStoredAndNamedInTheRegister()
{
    Stack s(database(), officeContext());

    QList<LookupItem> changeTypes;
    QVERIFY(s.lookups.list(LookupList::documentChangeType(), &changeTypes));
    QVERIFY(!changeTypes.isEmpty());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("GA Plan"), SpaceKind::File, &documentId));
    QVERIFY(s.filePublisher.upload(documentId, QStringLiteral("ga.pdf"),
                                   QByteArrayLiteral("%PDF-1.4"),
                                   QStringLiteral("application/pdf"), QString(), QString()));

    DocumentRevisionControl control;
    control.changeTypeId  = changeTypes.last().id;
    control.effectiveDate = QDate(2026, 6, 1);
    QVERIFY2(s.filePublisher.publish(documentId, QStringLiteral("As built"), control),
             qPrintable(s.filePublisher.errorString()));

    // The register shows the **name**, looked up from the list, so a later
    // correction to the spelling shows through on an old revision too (§4).
    std::optional<DocumentRegisterReader::Row> row;
    QVERIFY(s.registerReader.rowFor(documentId, QDate(2026, 6, 1), &row));
    QVERIFY(row.has_value());
    QCOMPARE(row->changeTypeName, changeTypes.last().name);
    QCOMPARE(row->effectiveDate, QDate(2026, 6, 1));
}

void TestDocumentRevisionControl::aFutureEffectiveDateReadsAsTakesEffect()
{
    // §3.2: the distinction matters to anybody reading a manual on board —
    // it says this revision is not the one to work to yet.
    const QString phrase =
        DocumentRevisionLine::effectivePhrase(QDate(2027, 3, 15), QDate(2026, 12, 5));
    QCOMPARE(phrase, QStringLiteral("takes effect 15 Mar 2027"));

    QCOMPARE(DocumentRevisionLine::full(2, QStringLiteral("Periodic review"),
                                        QDate(2027, 3, 15), QDate(2026, 12, 5)),
             QStringLiteral("Rev 2 · Periodic review · takes effect 15 Mar 2027"));
}

void TestDocumentRevisionControl::todaysEffectiveDateReadsAsEffective()
{
    QCOMPARE(DocumentRevisionLine::effectivePhrase(QDate(2026, 12, 5), QDate(2026, 12, 5)),
             QStringLiteral("effective 05 Dec 2026"));
    QCOMPARE(DocumentRevisionLine::effectivePhrase(QDate(2026, 1, 1), QDate(2026, 12, 5)),
             QStringLiteral("effective 01 Jan 2026"));

    // No date at all says nothing rather than saying "effective —".
    QCOMPARE(DocumentRevisionLine::effectivePhrase(QDate(), QDate(2026, 12, 5)), QString());
}

void TestDocumentRevisionControl::theRevisionLineReadsTheSameWherever()
{
    // §3.2 asks for one line, worded identically on the page header, the
    // document overview, History and the register. One composer is what makes
    // that true, so this is the shape every one of those shows.
    QCOMPARE(DocumentRevisionLine::full(0, QStringLiteral("First issue"),
                                        QDate(2026, 12, 1), QDate(2026, 12, 5)),
             QStringLiteral("Rev 0 · First issue · effective 01 Dec 2026"));

    // And where a revision has no effective date — published before this
    // step — the day it was published stands in rather than nothing (§3.2).
    const QDateTime publishedAt(QDate(2026, 2, 3), QTime(10, 0), QTimeZone::utc());
    QCOMPARE(DocumentRevisionLine::fullOrPublished(1, QString(), QDate(), publishedAt,
                                                   QDate(2026, 12, 5)),
             QStringLiteral("Rev 1 · 03 Feb 2026"));
}

void TestDocumentRevisionControl::aRevisionPublishedBeforeThisStepHasNeither()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &documentId));
    QString pageId;
    QVERIFY(s.pages.create(documentId, QString(), QStringLiteral("Circular 01"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("Circular 01"),
                              paragraph(QStringLiteral("First issue"))));
    QVERIFY(s.publisher.publishPage(pageId, QStringLiteral("First issue"), anyControl(s)));

    // What migration 018 leaves behind on an older revision: both columns
    // NULL, because inventing a change type for a record somebody already
    // signed off is not this program's to do (§3.2).
    QSqlQuery clear(database());
    QVERIFY(clear.exec(QStringLiteral(
        "UPDATE document_page_revision SET change_type_id = NULL, effective_date = NULL")));

    QList<DocumentHistoryReader::PageHistoryEntry> history;
    QVERIFY(s.history.listPageHistory(pageId, &history));
    QCOMPARE(history.size(), 1);
    QVERIFY(history.at(0).revision.changeTypeId.isEmpty());
    QVERIFY(!history.at(0).revision.effectiveDate.isValid());

    // And it still reads as a revision, with a date — the day it was
    // published — rather than as a blank line.
    std::optional<DocumentRegisterReader::Row> row;
    QVERIFY(s.registerReader.rowFor(documentId, QDate::currentDate(), &row));
    QVERIFY(row.has_value());
    QVERIFY(row->changeTypeName.isEmpty());
    QVERIFY(!row->effectiveDate.isValid());
}

QTEST_MAIN(TestDocumentRevisionControl)
#include "tst_DocumentRevisionControl.moc"
