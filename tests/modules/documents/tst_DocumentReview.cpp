#include "DocumentHistoryTestSupport.h"

#include "modules/documents/DocumentReviewAlertProvider.h"

#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **Review** (document-control-register-spec.md §3.6, §9): when a document is
// next due, how that reads, and what the sidebar badge counts.
//
// The date is **computed, never stored** (CLAUDE.md §6.7): a stored next-due
// date would go stale the moment a revision was published, and a stale "due
// in 20 days" is worse than no date at all.
class TestDocumentReview : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // The domain rule, asked with plain values (§8).
    void nextDueCountsFromTheEffectiveDate();
    void nextDueCountsFromTheLaterOfTheTwo();
    void nextDueIsNothingWithoutAnInterval();
    void nextDueIsNothingWithNothingToCountFrom();
    void urgencyIsAmberWithinThirtyDaysAndRedAfter();
    void thePhraseSaysDueOrOverdue();

    // What the register and the overview read.
    void aPublishedDocumentWithAnIntervalIsDueFromItsEffectiveDate();
    void aRecordedReviewPushesTheNextOneOut();
    void aDraftIsNeverOverdue();
    void aReviewThatFoundNoChangeIsKept();

    // The sidebar badge and the daily banner.
    void theAlertProviderCountsOverdueAndDueSoon();
    void theAlertProviderCountsAgainstTheRightVessel();
    void theAlertProviderReportsCompanyDocumentsUnderCompany();
    void theAlertProviderIgnoresWhatIsNotDue();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // A File document published with a given effective date and review
    // interval — the shortest route to a document that falls due.
    QString dueDocument(Stack& s, const QString& vesselId, const QString& name,
                        const QDate& effective, int intervalMonths);

    QString m_connectionName;
};

void TestDocumentReview::init()
{
    m_connectionName = QStringLiteral("review_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentReview::cleanup()
{
    closeDatabase(m_connectionName);
}

QString TestDocumentReview::dueDocument(Stack& s, const QString& vesselId,
                                        const QString& name, const QDate& effective,
                                        int intervalMonths)
{
    QString documentId;
    if (!addDocumentIn(s, vesselId, QString(), name, SpaceKind::File, &documentId)) {
        qWarning() << "could not add the document:" << s.spaceWrites.errorString();
        return QString();
    }
    if (!s.filePublisher.upload(documentId, QStringLiteral("plan.pdf"),
                                QByteArrayLiteral("%PDF-1.4"),
                                QStringLiteral("application/pdf"), QString(), QString())) {
        return QString();
    }

    DocumentRevisionControl control = anyControl(s);
    control.effectiveDate           = effective;
    if (!s.filePublisher.publish(documentId, QStringLiteral("First issue"), control)) {
        qWarning() << "could not publish:" << s.filePublisher.errorString();
        return QString();
    }

    DocumentControlWrites::Properties properties;
    properties.reviewIntervalMonths = intervalMonths;
    if (!s.controlWrites.saveProperties(documentId, properties)) {
        qWarning() << "could not save the properties:" << s.controlWrites.errorString();
        return QString();
    }
    return documentId;
}

void TestDocumentReview::nextDueCountsFromTheEffectiveDate()
{
    // §3.6: the latest revision's effective date plus the interval.
    QCOMPARE(nextReviewDue(QDate(2026, 1, 15), QDate(), 12), QDate(2027, 1, 15));
    QCOMPARE(nextReviewDue(QDate(2026, 1, 15), QDate(), 6), QDate(2026, 7, 15));

    // A month count, not 365 days: "annually" means the same date next year,
    // leap year or not.
    QCOMPARE(nextReviewDue(QDate(2024, 2, 29), QDate(), 12), QDate(2025, 2, 28));
}

void TestDocumentReview::nextDueCountsFromTheLaterOfTheTwo()
{
    // §3.6: **the later of** the two, because either can be the more recent
    // look at the document — a revision issued after a review, or a review
    // that found the current revision still right.
    QCOMPARE(nextReviewDue(QDate(2026, 1, 15), QDate(2026, 6, 1), 12), QDate(2027, 6, 1));
    QCOMPARE(nextReviewDue(QDate(2026, 8, 1), QDate(2026, 6, 1), 12), QDate(2027, 8, 1));
}

void TestDocumentReview::nextDueIsNothingWithoutAnInterval()
{
    // "No periodic review" is the honest answer for a drawing (§3.6), and an
    // invalid date is how it is said — not a date far in the future.
    QVERIFY(!nextReviewDue(QDate(2026, 1, 15), QDate(2026, 6, 1), 0).isValid());
    QVERIFY(!nextReviewDue(QDate(2026, 1, 15), QDate(), -1).isValid());
}

void TestDocumentReview::nextDueIsNothingWithNothingToCountFrom()
{
    // §3.6: "a document nobody has ever published is not overdue for review,
    // it is simply a draft."
    QVERIFY(!nextReviewDue(QDate(), QDate(), 12).isValid());
}

void TestDocumentReview::urgencyIsAmberWithinThirtyDaysAndRedAfter()
{
    const QDate today(2026, 12, 5);

    QCOMPARE(reviewUrgency(QDate(), today), ReviewUrgency::None);
    QCOMPARE(reviewUrgency(today.addDays(90), today), ReviewUrgency::Scheduled);

    // 30 days is the threshold §3.6 names, and the boundary is inside it:
    // a review due in exactly 30 days is due soon.
    QCOMPARE(reviewUrgency(today.addDays(kReviewDueSoonDays), today), ReviewUrgency::DueSoon);
    QCOMPARE(reviewUrgency(today.addDays(kReviewDueSoonDays + 1), today),
             ReviewUrgency::Scheduled);
    QCOMPARE(reviewUrgency(today.addDays(1), today), ReviewUrgency::DueSoon);

    // The day itself is still due soon; the day after is overdue.
    QCOMPARE(reviewUrgency(today, today), ReviewUrgency::DueSoon);
    QCOMPARE(reviewUrgency(today.addDays(-1), today), ReviewUrgency::Overdue);
}

void TestDocumentReview::thePhraseSaysDueOrOverdue()
{
    const QDate today(2026, 12, 5);

    QCOMPARE(nextReviewPhrase(QDate(2027, 3, 15), today),
             QStringLiteral("Next review due 15 Mar 2027"));
    QCOMPARE(nextReviewPhrase(QDate(2026, 3, 15), today),
             QStringLiteral("Review overdue since 15 Mar 2026"));

    // §3.6: "no review date" is said by showing nothing rather than by a line
    // that says nothing.
    QCOMPARE(nextReviewPhrase(QDate(), today), QString());
}

void TestDocumentReview::aPublishedDocumentWithAnIntervalIsDueFromItsEffectiveDate()
{
    Stack s(database(), officeContext());

    const QString documentId = dueDocument(s, QString(), QStringLiteral("GA Plan"),
                                           QDate(2026, 1, 15), 12);
    QVERIFY(!documentId.isEmpty());

    std::optional<DocumentRegisterReader::Row> row;
    QVERIFY(s.registerReader.rowFor(documentId, QDate(2026, 12, 5), &row));
    QVERIFY(row.has_value());
    QCOMPARE(row->nextReviewDue, QDate(2027, 1, 15));

    // 41 days ahead of 5 December 2026 — scheduled, not yet amber.
    QCOMPARE(row->reviewUrgency, ReviewUrgency::Scheduled);

    // Asked again on a later day it is amber, and later still red. The same
    // row, the same stored data, a different day — which is exactly why the
    // date is computed and not stored.
    QVERIFY(s.registerReader.rowFor(documentId, QDate(2026, 12, 20), &row));
    QCOMPARE(row->reviewUrgency, ReviewUrgency::DueSoon);
    QVERIFY(s.registerReader.rowFor(documentId, QDate(2027, 2, 1), &row));
    QCOMPARE(row->reviewUrgency, ReviewUrgency::Overdue);
}

void TestDocumentReview::aRecordedReviewPushesTheNextOneOut()
{
    Stack s(database(), officeContext());

    const QString documentId = dueDocument(s, QString(), QStringLiteral("GA Plan"),
                                           QDate(2026, 1, 15), 12);
    QVERIFY(!documentId.isEmpty());

    // §3.6: a review that found **no change needed**. A review that finds one
    // is simply a new revision, which is why there is nothing else to record.
    QVERIFY2(s.controlWrites.recordReview(documentId, QDate(2026, 11, 1),
                                          QStringLiteral("Still current")),
             qPrintable(s.controlWrites.errorString()));

    std::optional<DocumentRegisterReader::Row> row;
    QVERIFY(s.registerReader.rowFor(documentId, QDate(2026, 12, 5), &row));
    QVERIFY(row.has_value());
    QCOMPARE(row->nextReviewDue, QDate(2027, 11, 1));
    QCOMPARE(row->reviewUrgency, ReviewUrgency::Scheduled);
}

void TestDocumentReview::aDraftIsNeverOverdue()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Draft Manual"), SpaceKind::Manual, &documentId));

    DocumentControlWrites::Properties properties;
    properties.reviewIntervalMonths = 12;
    QVERIFY(s.controlWrites.saveProperties(documentId, properties));

    std::optional<DocumentRegisterReader::Row> row;
    QVERIFY(s.registerReader.rowFor(documentId, QDate(2027, 12, 5), &row));
    QVERIFY(row.has_value());
    QCOMPARE(row->status, DocumentStatus::Draft);
    QVERIFY2(!row->nextReviewDue.isValid(),
             "§3.6: nothing published, nothing to count from");
    QCOMPARE(row->reviewUrgency, ReviewUrgency::None);
}

void TestDocumentReview::aReviewThatFoundNoChangeIsKept()
{
    Stack s(database(), officeContext());

    QString documentId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &documentId));
    QVERIFY(s.controlWrites.recordReview(documentId, QDate(2026, 11, 1),
                                         QStringLiteral("Reviewed, no change needed")));
    QVERIFY(s.controlWrites.recordReview(documentId, QDate(2025, 11, 1),
                                         QStringLiteral("Reviewed, no change needed")));

    // Every review is kept, not just the latest: the record of having looked
    // is what an audit asks for (§7).
    QList<DocumentReview> reviews;
    QVERIFY(s.reviews.listFor(documentId, &reviews));
    QCOMPARE(reviews.size(), 2);
    QCOMPARE(reviews.first().reviewedOn, QDate(2026, 11, 1)); // newest first
    QCOMPARE(reviews.first().note, QStringLiteral("Reviewed, no change needed"));

    // And the latest is what the next-due date counts from.
    QHash<QString, QDate> latest;
    QVERIFY(s.reviews.latestDates(&latest));
    QCOMPARE(latest.value(documentId), QDate(2026, 11, 1));
}

void TestDocumentReview::theAlertProviderCountsOverdueAndDueSoon()
{
    Stack s(database(), officeContext());

    // One overdue, one due soon, counted together: §3.6 asks the badge for
    // "overdue and due-soon reviews", because both are something to do.
    QVERIFY(!dueDocument(s, QString(), QStringLiteral("Overdue Plan"),
                         QDate::currentDate().addYears(-2), 12).isEmpty());
    QVERIFY(!dueDocument(s, QString(), QStringLiteral("Due Soon Plan"),
                         QDate::currentDate().addMonths(-12).addDays(10), 12).isEmpty());

    DocumentReviewAlertProvider provider(s.scope, s.registerReader, officeContext());
    const QList<VesselAttentionCount> counts = provider.attentionByVessel();

    QCOMPARE(counts.size(), 1);
    QCOMPARE(counts.first().count, 2);
}

void TestDocumentReview::theAlertProviderCountsAgainstTheRightVessel()
{
    Stack s(database(), officeContext());

    Vessel vessel;
    vessel.name      = QStringLiteral("MV One");
    vessel.imoNumber = QStringLiteral("9111113");
    QString vesselId;
    QVERIFY2(s.vessels.create(vessel, &vesselId), qPrintable(s.vessels.errorString()));

    QVERIFY(!dueDocument(s, vesselId, QStringLiteral("Ship Plan"),
                         QDate::currentDate().addYears(-2), 12).isEmpty());

    // §3.6: "Vessel library documents count against their vessel." A count
    // landing on the wrong ship would send somebody to the wrong library.
    DocumentReviewAlertProvider provider(s.scope, s.registerReader, officeContext());
    const QList<VesselAttentionCount> counts = provider.attentionByVessel();

    QCOMPARE(counts.size(), 1);
    QCOMPARE(counts.first().vesselId, vesselId);
    QCOMPARE(counts.first().vesselName, QStringLiteral("MV One"));
    QCOMPARE(counts.first().count, 1);
}

void TestDocumentReview::theAlertProviderReportsCompanyDocumentsUnderCompany()
{
    Stack s(database(), officeContext());

    QVERIFY(!dueDocument(s, QString(), QStringLiteral("Company Plan"),
                         QDate::currentDate().addYears(-2), 12).isEmpty());

    // §3.6 asked whether a count belonging to no vessel could be expressed
    // without changing app/. It can: an empty vessel id is this module's
    // settled word for the Company library, and the banner takes it to mean
    // "do not change the selected vessel".
    DocumentReviewAlertProvider provider(s.scope, s.registerReader, officeContext());
    const QList<VesselAttentionCount> counts = provider.attentionByVessel();

    QCOMPARE(counts.size(), 1);
    QVERIFY(counts.first().vesselId.isEmpty());

    // **"Company library", not "Company"** (step4-followups-spec.md §6):
    // the attention panel lists this beside vessel names, where a bare
    // "Company" reads as the name of a ship. The Library drop-down still
    // says "Company", which is DocumentLibraryScope's word and unchanged.
    QCOMPARE(counts.first().vesselName, QStringLiteral("Company library"));
}

void TestDocumentReview::theAlertProviderIgnoresWhatIsNotDue()
{
    Stack s(database(), officeContext());

    // Published today with a year to run, a draft with an interval, and a
    // document with no interval at all — none of them is anything to do.
    QVERIFY(!dueDocument(s, QString(), QStringLiteral("Fresh Plan"),
                         QDate::currentDate(), 12).isEmpty());
    QVERIFY(!dueDocument(s, QString(), QStringLiteral("No Review Plan"),
                         QDate::currentDate().addYears(-5), 0).isEmpty());

    QString draftId;
    QVERIFY(addDocument(s, QStringLiteral("Draft Manual"), SpaceKind::Manual, &draftId));
    DocumentControlWrites::Properties properties;
    properties.reviewIntervalMonths = 12;
    QVERIFY(s.controlWrites.saveProperties(draftId, properties));

    // alerts-spec §3: only vessels with a count above zero belong in the
    // result, so an installation with nothing outstanding shows no badge.
    DocumentReviewAlertProvider provider(s.scope, s.registerReader, officeContext());
    QCOMPARE(provider.attentionByVessel().size(), 0);
}

QTEST_MAIN(TestDocumentReview)
#include "tst_DocumentReview.moc"
