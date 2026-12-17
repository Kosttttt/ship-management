#include "CertificateStateTestSupport.h"
#include "CertificateTestSupport.h"

#include "core/AppSettingRepository.h"
#include "core/VesselRepository.h"
#include "modules/certificates/CertificateAlertProvider.h"
#include "modules/certificates/data/CertificateAttachmentRepository.h"
#include "modules/certificates/data/CertificateExtensionRepository.h"
#include "modules/certificates/data/CertificateRepository.h"
#include "modules/certificates/data/EndorsementRepository.h"
#include "modules/certificates/domain/CertificateAttention.h"
#include "modules/certificates/service/CertificateListRows.h"

#include <QtTest>

using namespace CertificateStateTestSupport;
using namespace CertificateTestSupport;

// **One definition of "needs attention", and everybody asks it**
// (certificate-updates-spec.md §3).
//
// The developer's complaint was that the attention line was always full and
// had stopped meaning anything. An intermediate survey window is open for
// eighteen months and an annual one for six, and a certificate sat in the
// line for the whole of that time. So an open window is still coloured and
// still reads "Survey Due", but only *counts* in its last N days — a new
// threshold, 30 by default.
//
// The first half of this suite is the rule itself, as a pure function with no
// database. The second half is the part that was debt until this round: the
// sidebar badge and the ⚠ filter now return the same number for the same
// data, because they are the same call.
class TestCertificateNeedsAttention : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §10: "Window open with 31 and with 30 days left, at the threshold edge."
    void anOpenWindowCountsOnlyInsideTheClosingThreshold();
    void theThresholdIsRead_data();
    void theThresholdIsRead();

    // §10: "Window opening (Due Soon) is not counted."
    void aWindowThatHasNotOpenedIsNeverCounted();

    // §10: "Overdue, expired, critical and expiring soon are counted."
    void theFourRealProblemsAreStillCounted();
    void aValidCertificateIsNotCounted();

    // §10: "An extension that is expiring is counted."
    void anExpiringExtensionIsCounted();

    // §3: "the reason line … adds '— closes in 12 days'".
    void theReasonLineSaysHowLongAnOpenWindowHasLeft();

    // §3 and §10: "the badge count and the ⚠ filter's row count agree for the
    // same data".
    void theBadgeCountEqualsTheFilterCount();
    void anOpenWindowIsLeftOutOfBothOfThem();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // A certificate whose first anniversary window is open on `today`, built
    // so the test can name the day the window closes.
    //
    // Five-year term expiring 2030-06-01, so the first anniversary is
    // 2026-06-01 and its window runs 2026-03-01 to 2026-09-01.
    static CertificateState inWindowOn(QDate today, const AlertThresholds& thresholds)
    {
        const Certificate certificate = certificateExpiring(QDate(2030, 6, 1));
        return computeCertificateState(certificate, {}, thresholds, today);
    }

    static QDate windowClose() { return QDate(2026, 9, 1); }

    QString m_connectionName;
};

void TestCertificateNeedsAttention::init()
{
    m_connectionName = QStringLiteral("attention_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestCertificateNeedsAttention::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestCertificateNeedsAttention::anOpenWindowCountsOnlyInsideTheClosingThreshold()
{
    AlertThresholds thresholds;
    QCOMPARE(thresholds.surveyClosingDays, 30);

    // 31 days before the window closes: coloured, not counted.
    const QDate          farOut = windowClose().addDays(-31);
    const CertificateState far  = inWindowOn(farOut, thresholds);
    QCOMPARE(far.survey, SurveySeverity::InWindow);
    QCOMPARE(far.display, DisplayStatus::SurveyDue); // the row is unchanged
    QVERIFY2(!needsAttention(far, thresholds, farOut),
             "an open window with 31 days left must not be counted");

    // 30 days: now it counts.
    const QDate          atEdge = windowClose().addDays(-30);
    const CertificateState edge = inWindowOn(atEdge, thresholds);
    QCOMPARE(edge.survey, SurveySeverity::InWindow);
    QCOMPARE(edge.display, DisplayStatus::SurveyDue);
    QVERIFY2(needsAttention(edge, thresholds, atEdge),
             "an open window with 30 days left must be counted");
}

void TestCertificateNeedsAttention::theThresholdIsRead_data()
{
    QTest::addColumn<int>("closingDays");
    QTest::addColumn<int>("daysLeft");
    QTest::addColumn<bool>("counted");

    // The threshold is a setting, so the edge has to move with it rather
    // than being 30 for ever.
    QTest::newRow("7 days, 8 left")  << 7 << 8 << false;
    QTest::newRow("7 days, 7 left")  << 7 << 7 << true;
    QTest::newRow("90 days, 91")     << 90 << 91 << false;
    QTest::newRow("90 days, 90")     << 90 << 90 << true;
}

void TestCertificateNeedsAttention::theThresholdIsRead()
{
    QFETCH(int, closingDays);
    QFETCH(int, daysLeft);
    QFETCH(bool, counted);

    AlertThresholds thresholds;
    thresholds.surveyClosingDays = closingDays;

    const QDate            today = windowClose().addDays(-daysLeft);
    const CertificateState state = inWindowOn(today, thresholds);
    QCOMPARE(state.survey, SurveySeverity::InWindow);
    QCOMPARE(needsAttention(state, thresholds, today), counted);
}

void TestCertificateNeedsAttention::aWindowThatHasNotOpenedIsNeverCounted()
{
    AlertThresholds thresholds;

    // 45 days before the window opens on 2026-03-01, which is inside the
    // 90-day due-soon threshold, so the row does read "Due Soon".
    const QDate            today = QDate(2026, 1, 15);
    const CertificateState state = inWindowOn(today, thresholds);
    QCOMPARE(state.survey, SurveySeverity::DueSoon);
    QCOMPARE(state.display, DisplayStatus::DueSoon);

    // §3: never counted. Nothing can be done about it today and nothing goes
    // wrong on the day it opens — this is most of what used to fill the line.
    QVERIFY(!needsAttention(state, thresholds, today));
}

void TestCertificateNeedsAttention::theFourRealProblemsAreStillCounted()
{
    AlertThresholds thresholds;

    // Expired.
    const QDate expiredDay = QDate(2026, 6, 1);
    const CertificateState expired =
        computeCertificateState(certificateExpiring(QDate(2026, 5, 1)), {}, thresholds,
                                expiredDay);
    QCOMPARE(expired.display, DisplayStatus::Expired);
    QVERIFY(needsAttention(expired, thresholds, expiredDay));

    // Survey overdue: the day after the window closed.
    const QDate            overdueDay = windowClose().addDays(1);
    const CertificateState overdue    = inWindowOn(overdueDay, thresholds);
    QCOMPARE(overdue.display, DisplayStatus::SurveyOverdue);
    QVERIFY(needsAttention(overdue, thresholds, overdueDay));

    // Critical: 20 days to expiry, inside the 30-day threshold.
    const QDate criticalDay = QDate(2026, 6, 1);
    const CertificateState critical =
        computeCertificateState(certificateExpiring(QDate(2026, 6, 21)), {}, thresholds,
                                criticalDay);
    QCOMPARE(critical.expiry, ExpirySeverity::Critical);
    QVERIFY(needsAttention(critical, thresholds, criticalDay));

    // Expiring soon: 50 days, inside 60 and outside 30.
    const CertificateState soon =
        computeCertificateState(certificateExpiring(QDate(2026, 7, 21)), {}, thresholds,
                                criticalDay);
    QCOMPARE(soon.expiry, ExpirySeverity::ExpiringSoon);
    QVERIFY(needsAttention(soon, thresholds, criticalDay));
}

void TestCertificateNeedsAttention::aValidCertificateIsNotCounted()
{
    AlertThresholds        thresholds;
    const QDate            today = QDate(2026, 6, 1);
    const CertificateState state =
        computeCertificateState(certificateExpiring(QDate(2031, 1, 1)), {}, thresholds, today);
    QCOMPARE(state.display, DisplayStatus::Valid);
    QVERIFY(!needsAttention(state, thresholds, today));
}

void TestCertificateNeedsAttention::anExpiringExtensionIsCounted()
{
    AlertThresholds thresholds;
    const QDate     today = QDate(2026, 6, 1);

    // The certificate itself expired long ago; a short-term extension runs
    // for another ten days. §3 leaves this exactly as it was: the extension's
    // own date goes through the same thresholds, so it arrives as Critical.
    const CertificateState state =
        computeCertificateState(certificateExpiring(QDate(2026, 1, 1)), {}, thresholds, today,
                                QDate(2026, 6, 11));
    QCOMPARE(state.expiry, ExpirySeverity::Critical);
    QVERIFY(needsAttention(state, thresholds, today));
}

void TestCertificateNeedsAttention::theReasonLineSaysHowLongAnOpenWindowHasLeft()
{
    AlertThresholds thresholds;

    // Inside the threshold: the sentence says how long is left, which is the
    // only thing on screen that explains why the row has started counting.
    const QDate            inside = windowClose().addDays(-12);
    const CertificateState close  = inWindowOn(inside, thresholds);
    QVERIFY2(close.reason.contains(QStringLiteral("closes in 12 days")),
             qPrintable(close.reason));

    // Outside it: nothing is added, because nothing has changed.
    const QDate            outside = windowClose().addDays(-60);
    const CertificateState far     = inWindowOn(outside, thresholds);
    QVERIFY2(!far.reason.contains(QStringLiteral("closes in")), qPrintable(far.reason));

    // The two days that would otherwise read "in 1 days" and "in 0 days".
    const QDate            tomorrow = windowClose().addDays(-1);
    const CertificateState one      = inWindowOn(tomorrow, thresholds);
    QVERIFY2(one.reason.contains(QStringLiteral("closes tomorrow")), qPrintable(one.reason));

    const CertificateState zero = inWindowOn(windowClose(), thresholds);
    QVERIFY2(zero.reason.contains(QStringLiteral("closes today")), qPrintable(zero.reason));
}

void TestCertificateNeedsAttention::theBadgeCountEqualsTheFilterCount()
{
    QSqlDatabase db = database();

    QVERIFY(!seedVessel(db, QStringLiteral("v1"), QStringLiteral("MV Alpha"),
                        QStringLiteral("9074729"))
                 .isEmpty());
    QVERIFY(!seedVessel(db, QStringLiteral("v2"), QStringLiteral("MV Bravo"),
                        QStringLiteral("9319466"))
                 .isEmpty());

    // A deliberately mixed set: two that count on Alpha, one on Bravo, and
    // several that do not count at all.
    const QDate longAgo = QDate(2022, 1, 1);
    const QDate today    = QDate::currentDate();
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("a1"), QStringLiteral("v1"),
                                        QStringLiteral("Expired"), QStringLiteral("STATUTORY"),
                                        longAgo, today.addDays(-10))
                 .isEmpty());
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("a2"), QStringLiteral("v1"),
                                        QStringLiteral("Critical"), QStringLiteral("CLASS"),
                                        longAgo, today.addDays(10))
                 .isEmpty());
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("a3"), QStringLiteral("v1"),
                                        QStringLiteral("Fine"), QStringLiteral("CLASS"), longAgo,
                                        today.addYears(4))
                 .isEmpty());
    QVERIFY(!seedCategorisedCertificate(db, QStringLiteral("b1"), QStringLiteral("v2"),
                                        QStringLiteral("Expired too"),
                                        QStringLiteral("STATUTORY"), longAgo,
                                        today.addDays(-3))
                 .isEmpty());

    const InstallationContext       context = officeContext();
    VesselRepository                vessels(db, context);
    CertificateRepository           certificates(db, context);
    EndorsementRepository           endorsements(db, context);
    CertificateExtensionRepository  extensions(db, context);
    CertificateAttachmentRepository attachments(db, context);
    AppSettingRepository            appSettings(db);

    CertificateAlertProvider provider(vessels, certificates, endorsements, extensions,
                                      attachments, appSettings, context);
    const QList<VesselAttentionCount> badge = provider.attentionByVessel();

    // The same question the list screen asks when the ⚠ entry is picked.
    CertificateListRows rows(certificates, endorsements, extensions, attachments, appSettings);
    CertificateListCriteria criteria;
    criteria.status = CertificateStatusFilter::NeedsAttention;

    QCOMPARE(badge.size(), 2);
    for (const VesselAttentionCount& entry : badge) {
        QList<CertificateListRows::Row>           filtered;
        QList<CertificateListRows::CategoryTally> tallies;
        QVERIFY2(rows.build(entry.vesselId, criteria, QDate::currentDate(), &filtered, &tallies),
                 qPrintable(rows.errorString()));
        QCOMPARE(entry.count, static_cast<int>(filtered.size()));
    }
    QCOMPARE(badge.at(0).count, 2); // Alpha
    QCOMPARE(badge.at(1).count, 1); // Bravo
}

void TestCertificateNeedsAttention::anOpenWindowIsLeftOutOfBothOfThem()
{
    QSqlDatabase db = database();
    QVERIFY(!seedVessel(db, QStringLiteral("v1"), QStringLiteral("MV Alpha"),
                        QStringLiteral("9074729"))
                 .isEmpty());

    // One certificate, with an annual survey whose first window opened three
    // months ago and closes in three months. Before §3 this vessel would have
    // had a badge of 1 for the whole eighteen or six months of its windows;
    // now it has none until the window is nearly shut.
    const QDate today = QDate::currentDate();
    QVERIFY(!seedCertificateWithSchedule(db, QStringLiteral("c1"), QStringLiteral("v1"),
                                         QStringLiteral("Safety Equipment"),
                                         QStringLiteral("5"), today.addYears(-1).addDays(-1),
                                         today.addYears(4), /*requiresAnnual=*/true)
                 .isEmpty());

    const InstallationContext       context = officeContext();
    VesselRepository                vessels(db, context);
    CertificateRepository           certificates(db, context);
    EndorsementRepository           endorsements(db, context);
    CertificateExtensionRepository  extensions(db, context);
    CertificateAttachmentRepository attachments(db, context);
    AppSettingRepository            appSettings(db);

    CertificateListRows     rows(certificates, endorsements, extensions, attachments,
                                 appSettings);
    CertificateListCriteria everything;

    QList<CertificateListRows::Row>           all;
    QList<CertificateListRows::CategoryTally> tallies;
    QVERIFY2(rows.build(QStringLiteral("v1"), everything, today, &all, &tallies),
             qPrintable(rows.errorString()));
    QCOMPARE(all.size(), 1);
    // The row itself still says Survey Due: §3 changes what is counted, not
    // what is shown.
    QCOMPARE(all.first().state.display, DisplayStatus::SurveyDue);
    QVERIFY2(!tallies.first().needsAttention,
             "an open window two months from closing must not mark the tab");

    CertificateListCriteria attention;
    attention.status = CertificateStatusFilter::NeedsAttention;
    QList<CertificateListRows::Row> filtered;
    QVERIFY(rows.build(QStringLiteral("v1"), attention, today, &filtered, &tallies));
    QVERIFY(filtered.isEmpty());

    CertificateAlertProvider provider(vessels, certificates, endorsements, extensions,
                                      attachments, appSettings, context);
    QVERIFY2(provider.attentionByVessel().isEmpty(),
             "the badge must agree with the filter, which found nothing");
}

// QTEST_MAIN rather than APPLESS: the second half of this suite opens a
// SQLite connection, which needs an application object.
QTEST_MAIN(TestCertificateNeedsAttention)
#include "tst_CertificateNeedsAttention.moc"
