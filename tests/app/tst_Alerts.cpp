#include "app/AlertBanner.h"
#include "app/AttentionLine.h"
#include "app/AlertProvider.h"
#include "app/IModule.h"
#include "app/MainWindow.h"
#include "app/ModuleRegistry.h"
#include "core/BackupSettings.h"
#include "core/AppSettingRepository.h"
#include "core/InstallationContext.h"
#include "core/MigrationRunner.h"
#include "core/VesselRepository.h"
#include "modules/certificates/CertificateAlertProvider.h"
#include "modules/certificates/data/CertificateAttachmentRepository.h"
#include "modules/certificates/data/CertificateExtensionRepository.h"
#include "modules/certificates/data/CertificateRepository.h"
#include "modules/certificates/data/EndorsementRepository.h"
#include "modules/certificates/ui/CertificateListWidget.h"

#include <QComboBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

// alerts-spec.md §9, the nine edge cases.
//
// Dates are anchored to QDate::currentDate() because the provider reads the
// clock itself (§4 step 3), so each expected count stays fixed on any run day.
class TestAlerts : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void nothingOutstandingMeansNoAttentionLineAndNoBadge();       // 1
    void oneVesselOutstandingInOfficeMode();                       // 2
    void viewSwitchesTheSelectorAndAppliesTheFilter();             // 2
    void multipleVesselsEachGetTheirOwnRow();                      // 3
    void viewOnOneVesselLeavesTheOtherRowsAlone();                 // 3
    void vesselModeShowsOnlyItsOwnVessel();                        // 4
    void vesselModeViewAppliesTheFilterWithNoSelector();           // 4
    void theAttentionLineShowsWhateverTheOldToastDateSays();       // 5, inverted by §2.2
    void badgeStillCountsOnADayTheBannerStaysSilent();             // 5
    void nothingOutstandingLeavesTheToastDateUntouched();          // 6
    void theShellNoLongerRecordsAToastDate();                      // 7, replaced by §2.2
    void unreadableThresholdsStillProduceCounts();                 // 8
    void badgeFollowsCertificatesChangedWithoutARestart();         // 9

    // vessel-archive-spec §4 and §8: the central claim of that spec, proved
    // rather than reasoned about in a comment.
    void archivingAVesselHidesItsCertificatesFromTheAlertSweep();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    static InstallationContext officeContext()
    {
        InstallationRecord record;
        record.id     = QStringLiteral("install-office");
        record.mode   = InstallationMode::Office;
        record.nodeId = QStringLiteral("OFFICE");
        return InstallationContext(record);
    }

    static InstallationContext vesselContext(const QString& vesselId)
    {
        InstallationRecord record;
        record.id              = QStringLiteral("install-vessel");
        record.mode            = InstallationMode::Vessel;
        record.nodeId          = QStringLiteral("VESSEL-9074729");
        record.vesselId        = vesselId;
        record.vesselName      = QStringLiteral("MV Aurora");
        record.vesselImoNumber = QStringLiteral("9074729");
        return InstallationContext(record);
    }

    QString seedVessel(const QString& id, const QString& name, const QString& imo);

    // An expired certificate: DisplayStatus::Expired, so it always counts.
    void seedOutstandingCertificate(const QString& id, const QString& vesselId);
    // A healthy one, five years to run and no survey required.
    void seedHealthyCertificate(const QString& id, const QString& vesselId);

    static AttentionLine* attentionOf(MainWindow& window);
    static AlertBanner*   bannerOf(MainWindow& window);
    static QComboBox*     sectionsOf(MainWindow& window);
    static QList<QPushButton*> viewButtonsOf(AlertBanner& banner);
    static QString       certificatesRowText(MainWindow& window);

    // MainWindow now builds the Settings page's database-backup section
    // (database-backup-spec §3), which needs somewhere the live database
    // could be and settings of its own. Both throwaway: no test may touch
    // the real data folder or the real settings (CLAUDE.md §10.1).
    QString       m_connectionName;
    QTemporaryDir m_dataFolder;
    QTemporaryDir m_settingsFolder;
};

void TestAlerts::init()
{
    m_connectionName = QStringLiteral("alerts_%1").arg(QTest::currentTestFunction());

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(QStringLiteral(":memory:"));
    QVERIFY(db.open());

    MigrationRunner runner(db, QStringLiteral(":/migrations"));
    QVERIFY2(runner.run(), qPrintable(runner.errorString()));

    QVERIFY(m_dataFolder.isValid());
    QVERIFY(m_settingsFolder.isValid());
    BackupSettings::setSettingsFileOverride(
        m_settingsFolder.filePath(QStringLiteral("%1.ini").arg(QTest::currentTestFunction())));
}

void TestAlerts::cleanup()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName);
        if (db.isOpen()) {
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(m_connectionName);
    BackupSettings::setSettingsFileOverride(QString());
}

QString TestAlerts::seedVessel(const QString& id, const QString& name, const QString& imo)
{
    QSqlQuery query(database());
    query.prepare(QStringLiteral(
        "INSERT INTO vessel (id, name, imo_number, created_at, created_by, updated_at,"
        " updated_by, is_deleted, origin_node, revision)"
        " VALUES (?, ?, ?, '2026-01-01T00:00:00Z', 'SEED', '2026-01-01T00:00:00Z', 'SEED',"
        " 0, 'OFFICE', 1)"));
    query.addBindValue(id);
    query.addBindValue(name);
    query.addBindValue(imo);
    query.exec();
    return id;
}

void TestAlerts::seedOutstandingCertificate(const QString& id, const QString& vesselId)
{
    const QDate expiry = QDate::currentDate().addDays(-10); // expired
    QSqlQuery   query(database());
    query.prepare(QStringLiteral(
        "INSERT INTO certificate (id, vessel_id, name, category, issue_date, expiry_date,"
        " requires_annual_survey, requires_intermediate_survey,"
        " created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES (?, ?, 'Lapsed Certificate', 'STATUTORY', ?, ?, 0, 0,"
        " '2026-01-01T00:00:00Z', 'SEED', '2026-01-01T00:00:00Z', 'SEED', 0, 'OFFICE', 1)"));
    query.addBindValue(id);
    query.addBindValue(vesselId);
    query.addBindValue(expiry.addYears(-5).toString(Qt::ISODate));
    query.addBindValue(expiry.toString(Qt::ISODate));
    QVERIFY(query.exec());
}

void TestAlerts::seedHealthyCertificate(const QString& id, const QString& vesselId)
{
    const QDate today = QDate::currentDate();
    QSqlQuery   query(database());
    query.prepare(QStringLiteral(
        "INSERT INTO certificate (id, vessel_id, name, category, issue_date, expiry_date,"
        " requires_annual_survey, requires_intermediate_survey,"
        " created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES (?, ?, 'Healthy Certificate', 'STATUTORY', ?, ?, 0, 0,"
        " '2026-01-01T00:00:00Z', 'SEED', '2026-01-01T00:00:00Z', 'SEED', 0, 'OFFICE', 1)"));
    query.addBindValue(id);
    query.addBindValue(vesselId);
    query.addBindValue(today.toString(Qt::ISODate));
    query.addBindValue(today.addYears(5).toString(Qt::ISODate));
    QVERIFY(query.exec());
}

// documents-layout-spec.md §2.2: the start-up banner is now a one-line
// attention line in the header, with the same per-vessel list behind it as a
// drop-down panel. The list is still an AlertBanner, which is why these
// helpers still find one — what changed is where it lives and when it is
// filled in, not what it contains.
AttentionLine* TestAlerts::attentionOf(MainWindow& window)
{
    return window.findChild<AttentionLine*>(QStringLiteral("attentionLine"));
}

AlertBanner* TestAlerts::bannerOf(MainWindow& window)
{
    return window.findChild<AlertBanner*>(QStringLiteral("alertBanner"));
}

QComboBox* TestAlerts::sectionsOf(MainWindow& window)
{
    return window.findChild<QComboBox*>(QStringLiteral("sectionSelector"));
}

QList<QPushButton*> TestAlerts::viewButtonsOf(AlertBanner& banner)
{
    QList<QPushButton*> buttons;
    for (QPushButton* button : banner.findChildren<QPushButton*>()) {
        if (button->objectName() == QLatin1String("alertBannerView")) {
            buttons.append(button);
        }
    }
    return buttons;
}

QString TestAlerts::certificatesRowText(MainWindow& window)
{
    QComboBox* sections = sectionsOf(window);
    // Entry 0 is Vessels, the last entry is Settings; the module sits
    // between. The count now rides on a drop-down entry rather than a
    // sidebar row, and says exactly the same thing (§2.2).
    return sections == nullptr ? QString() : sections->itemText(1);
}

void TestAlerts::nothingOutstandingMeansNoAttentionLineAndNoBadge()
{
    // §9 item 1.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedHealthyCertificate(QStringLiteral("c1"), QStringLiteral("v1"));

    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    // §2.2: no line at all when nothing needs attention — a line saying
    // nothing is wrong is a line in the way.
    QVERIFY2(!attentionOf(window)->isVisibleTo(&window),
             "nothing outstanding, so no attention line");
    QCOMPARE(certificatesRowText(window), QStringLiteral("Certificates"));
}

void TestAlerts::oneVesselOutstandingInOfficeMode()
{
    // §9 item 2.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedOutstandingCertificate(QStringLiteral("c1"), QStringLiteral("v1"));

    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    // The line is there, says what is outstanding, and has the same
    // per-vessel list behind it as the banner did (§2.2).
    AttentionLine* line = attentionOf(window);
    QVERIFY(line->isVisibleTo(&window));
    QVERIFY2(line->summary().contains(QStringLiteral("1 certificate")),
             qPrintable(line->summary()));
    QVERIFY2(line->summary().contains(QStringLiteral("1 vessel")),
             qPrintable(line->summary()));
    QCOMPARE(viewButtonsOf(*bannerOf(window)).size(), 1);
    QCOMPARE(certificatesRowText(window), QStringLiteral("Certificates (1)"));
}

void TestAlerts::viewSwitchesTheSelectorAndAppliesTheFilter()
{
    // §9 item 2, the drill-down half.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedVessel(QStringLiteral("v2"), QStringLiteral("MV Bravo"), QStringLiteral("9319466"));
    seedOutstandingCertificate(QStringLiteral("c1"), QStringLiteral("v2"));

    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    auto* selector = window.findChild<QComboBox*>(QStringLiteral("vesselSelector"));
    QVERIFY(selector != nullptr);
    QCOMPARE(selector->currentIndex(), -1); // nothing chosen yet

    viewButtonsOf(*bannerOf(window)).first()->click();

    // The selector now points at the vessel the banner named...
    QCOMPARE(selector->currentData().toString(), QStringLiteral("v2"));

    // ...the filter is on, and the certificates page is showing.
    // §2 turned the attention checkbox into the Status drop-down, so the
    // drill-down now shows up as that drop-down standing on ⚠ Needs attention.
    auto* filter = window.findChild<QComboBox*>(QStringLiteral("statusFilterCombo"));
    QVERIFY(filter != nullptr);
    QCOMPARE(filter->currentData().toInt(),
             static_cast<int>(CertificateStatusFilter::NeedsAttention));
    QCOMPARE(sectionsOf(window)->currentIndex(), 1);
}

void TestAlerts::multipleVesselsEachGetTheirOwnRow()
{
    // §9 item 3.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedVessel(QStringLiteral("v2"), QStringLiteral("MV Bravo"), QStringLiteral("9319466"));
    seedVessel(QStringLiteral("v3"), QStringLiteral("MV Charlie"), QStringLiteral("9247455"));
    seedOutstandingCertificate(QStringLiteral("c1"), QStringLiteral("v1"));
    seedOutstandingCertificate(QStringLiteral("c2"), QStringLiteral("v2"));
    seedHealthyCertificate(QStringLiteral("c3"), QStringLiteral("v3")); // no row for this one

    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    QCOMPARE(viewButtonsOf(*bannerOf(window)).size(), 2);
    QCOMPARE(certificatesRowText(window), QStringLiteral("Certificates (2)"));
}

void TestAlerts::viewOnOneVesselLeavesTheOtherRowsAlone()
{
    // §9 item 3: acting on one row must not disturb the others.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedVessel(QStringLiteral("v2"), QStringLiteral("MV Bravo"), QStringLiteral("9319466"));
    seedOutstandingCertificate(QStringLiteral("c1"), QStringLiteral("v1"));
    seedOutstandingCertificate(QStringLiteral("c2"), QStringLiteral("v2"));

    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());
    AlertBanner* banner = bannerOf(window);

    QCOMPARE(viewButtonsOf(*banner).size(), 2);
    viewButtonsOf(*banner).first()->click();

    // **Changed by documents-layout-spec.md §2.2.** The banner stayed up
    // after a drill-down because it was a strip across the window; the list
    // is now a drop-down panel, and a panel that stays open over the screen
    // somebody just asked to be taken to would be in the way. So the panel
    // closes — and the thing this test is actually about is unchanged: the
    // other vessel's row is still there, untouched, and the line still
    // reports both.
    QVERIFY2(!attentionOf(window)->isPanelVisible(), "the panel gets out of the way");
    QCOMPARE(viewButtonsOf(*banner).size(), 2);
    QVERIFY(attentionOf(window)->isVisibleTo(&window));
    QVERIFY2(attentionOf(window)->summary().contains(QStringLiteral("2 vessels")),
             qPrintable(attentionOf(window)->summary()));
}

void TestAlerts::vesselModeShowsOnlyItsOwnVessel()
{
    // §9 item 4. A second vessel's row exists in the database, as a future
    // sync might leave behind; the provider must not see it.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Aurora"), QStringLiteral("9074729"));
    seedVessel(QStringLiteral("v2"), QStringLiteral("MV Other"), QStringLiteral("9319466"));
    seedOutstandingCertificate(QStringLiteral("c1"), QStringLiteral("v1"));
    seedOutstandingCertificate(QStringLiteral("c2"), QStringLiteral("v2"));

    QSqlDatabase              db      = database();
    const InstallationContext context = vesselContext(QStringLiteral("v1"));
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    QCOMPARE(viewButtonsOf(*bannerOf(window)).size(), 1);
    QCOMPARE(certificatesRowText(window), QStringLiteral("Certificates (1)"));
}

void TestAlerts::vesselModeViewAppliesTheFilterWithNoSelector()
{
    // §9 item 4, the drill-down half: there is no selector to touch.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Aurora"), QStringLiteral("9074729"));
    seedOutstandingCertificate(QStringLiteral("c1"), QStringLiteral("v1"));

    QSqlDatabase              db      = database();
    const InstallationContext context = vesselContext(QStringLiteral("v1"));
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    QVERIFY(window.findChild<QComboBox*>(QStringLiteral("vesselSelector")) == nullptr);

    viewButtonsOf(*bannerOf(window)).first()->click();

    // §2 turned the attention checkbox into the Status drop-down, so the
    // drill-down now shows up as that drop-down standing on ⚠ Needs attention.
    auto* filter = window.findChild<QComboBox*>(QStringLiteral("statusFilterCombo"));
    QVERIFY(filter != nullptr);
    QCOMPARE(filter->currentData().toInt(),
             static_cast<int>(CertificateStatusFilter::NeedsAttention));
    QCOMPARE(sectionsOf(window)->currentIndex(), 1);
}

void TestAlerts::theAttentionLineShowsWhateverTheOldToastDateSays()
{
    // §9 item 5.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedOutstandingCertificate(QStringLiteral("c1"), QStringLiteral("v1"));

    QSqlDatabase db = database();
    QSqlQuery    already(db);
    already.prepare(QStringLiteral("UPDATE app_setting SET last_alert_toast_date = ?"));
    already.addBindValue(QDate::currentDate().toString(Qt::ISODate));
    QVERIFY(already.exec());

    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    // **Changed by documents-layout-spec.md §2.2.** The banner was a
    // once-a-day toast and stayed hidden if it had already been shown; the
    // attention line is permanent, so an old toast date no longer suppresses
    // anything. The behaviour the old assertion protected — "do not nag the
    // same toast twice in a day" — has no meaning for a line that is simply
    // always there, which is how §2.2 meets alerts-spec.md §8 instead.
    QVERIFY2(attentionOf(window)->isVisibleTo(&window),
             "the line is always there when something is outstanding");
}

void TestAlerts::badgeStillCountsOnADayTheBannerStaysSilent()
{
    // §9 item 5: the badge is independent of the once-a-day rule.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedOutstandingCertificate(QStringLiteral("c1"), QStringLiteral("v1"));

    QSqlDatabase db = database();
    QSqlQuery    already(db);
    already.prepare(QStringLiteral("UPDATE app_setting SET last_alert_toast_date = ?"));
    already.addBindValue(QDate::currentDate().toString(Qt::ISODate));
    QVERIFY(already.exec());

    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    // The count never depended on the toast date, and now neither does the
    // line (§2.2).
    QVERIFY(attentionOf(window)->isVisibleTo(&window));
    QCOMPARE(certificatesRowText(window), QStringLiteral("Certificates (1)"));
}

void TestAlerts::nothingOutstandingLeavesTheToastDateUntouched()
{
    // §9 item 6: it was not actually shown, so tomorrow it is still eligible.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedHealthyCertificate(QStringLiteral("c1"), QStringLiteral("v1"));

    QSqlDatabase db = database();
    QSqlQuery    yesterday(db);
    yesterday.prepare(QStringLiteral("UPDATE app_setting SET last_alert_toast_date = ?"));
    yesterday.addBindValue(QDate::currentDate().addDays(-1).toString(Qt::ISODate));
    QVERIFY(yesterday.exec());

    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());
    QVERIFY(!attentionOf(window)->isVisibleTo(&window));

    // Still true, and now true for a stronger reason: the shell does not
    // write this date at all any more (§2.2).
    AppSetting stored;
    QVERIFY(appSettings.read(&stored));
    QCOMPARE(stored.lastAlertToastDate, QDate::currentDate().addDays(-1));
}

void TestAlerts::theShellNoLongerRecordsAToastDate()
{
    // **Replaces showingTheBannerRecordsTheDateImmediately** (§9 item 7 of
    // alerts-spec.md), which asserted the opposite.
    //
    // That test protected a once-a-day toast: the date was recorded the
    // moment the banner was populated, so dismissing it without reading it
    // still counted as shown. documents-layout-spec.md §2.2 replaces the
    // toast with a line that is always on screen, so there is no "shown once"
    // to record and nothing a recorded date could suppress. The shell
    // therefore writes nothing — which this asserts, because a date still
    // being written would mean the old suppression was lying in wait.
    //
    // The column and AppSettingRepository::recordAlertToastShown() are left
    // alone: removing a stored setting is a decision of its own, and its own
    // repository test still covers it.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedOutstandingCertificate(QStringLiteral("c1"), QStringLiteral("v1"));

    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());
    QVERIFY(attentionOf(window)->isVisibleTo(&window));

    AppSetting stored;
    QVERIFY(appSettings.read(&stored));
    QVERIFY2(!stored.lastAlertToastDate.isValid(), "the shell recorded a toast date");

    // And a second window shows the line just the same: nothing suppresses
    // it, which is the whole of what "always current" buys.
    MainWindow second(context, vessels, appSettings, registry, db, m_dataFolder.path());
    QVERIFY(attentionOf(second)->isVisibleTo(&second));
}

void TestAlerts::unreadableThresholdsStillProduceCounts()
{
    // §9 item 8: the provider falls back to the hardcoded 30/60/90 defaults
    // rather than skipping the computation.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedOutstandingCertificate(QStringLiteral("c1"), QStringLiteral("v1"));

    QSqlDatabase db = database();
    QSqlQuery    wipe(db);
    QVERIFY(wipe.exec(QStringLiteral("DELETE FROM app_setting")));

    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    CertificateRepository     certificates(db, context);
    EndorsementRepository          endorsements(db, context);
    CertificateExtensionRepository extensions(db, context);
    CertificateAttachmentRepository attachmentRows(db, context);
    AppSettingRepository           appSettings(db);

    AppSetting unused;
    QVERIFY2(!appSettings.read(&unused), "the settings row really is gone");

    CertificateAlertProvider provider(vessels, certificates, endorsements, extensions,
                                      attachmentRows, appSettings, context);
    const QList<VesselAttentionCount> counts = provider.attentionByVessel();

    QCOMPARE(counts.size(), 1);
    QCOMPARE(counts.first().vesselId, QStringLiteral("v1"));
    QCOMPARE(counts.first().count, 1);
}

void TestAlerts::archivingAVesselHidesItsCertificatesFromTheAlertSweep()
{
    // vessel-archive-spec §4 claims no cascade is needed: archiving the one
    // vessel row is enough, because attentionByVessel() reaches certificates
    // only through VesselRepository::list(), which already excludes archived
    // rows. Nothing in the certificates module is touched by archive().
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedVessel(QStringLiteral("v2"), QStringLiteral("MV Bravo"), QStringLiteral("9319466"));
    seedOutstandingCertificate(QStringLiteral("c1"), QStringLiteral("v1"));
    seedOutstandingCertificate(QStringLiteral("c2"), QStringLiteral("v2"));

    QSqlDatabase                   db      = database();
    const InstallationContext      context = officeContext();
    VesselRepository               vessels(db, context);
    CertificateRepository          certificates(db, context);
    EndorsementRepository          endorsements(db, context);
    CertificateExtensionRepository extensions(db, context);
    CertificateAttachmentRepository attachmentRows(db, context);
    AppSettingRepository           appSettings(db);

    CertificateAlertProvider provider(vessels, certificates, endorsements, extensions,
                                      attachmentRows, appSettings, context);

    QCOMPARE(provider.attentionByVessel().size(), 2);

    QVERIFY2(vessels.archive(QStringLiteral("v2")), qPrintable(vessels.errorString()));

    const QList<VesselAttentionCount> afterArchive = provider.attentionByVessel();
    QCOMPARE(afterArchive.size(), 1);
    QCOMPARE(afterArchive.first().vesselId, QStringLiteral("v1"));

    // The certificate itself was never touched — it is still on file, still
    // not deleted, exactly as it was. Only its vessel is hidden.
    QSqlQuery stillThere(db);
    QVERIFY(stillThere.exec(QStringLiteral(
        "SELECT is_deleted FROM certificate WHERE id = 'c2'")));
    QVERIFY(stillThere.next());
    QCOMPARE(stillThere.value(0).toInt(), 0);

    // And it comes back on its own, with no second write to the certificate.
    QVERIFY2(vessels.restore(QStringLiteral("v2")), qPrintable(vessels.errorString()));

    const QList<VesselAttentionCount> afterRestore = provider.attentionByVessel();
    QCOMPARE(afterRestore.size(), 2);
}

void TestAlerts::badgeFollowsCertificatesChangedWithoutARestart()
{
    // §9 item 9: the badge is live within a session. The banner deliberately
    // is not — it is a startup snapshot.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));

    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());
    QCOMPARE(certificatesRowText(window), QStringLiteral("Certificates"));

    // Something becomes outstanding while the window is open.
    seedOutstandingCertificate(QStringLiteral("c1"), QStringLiteral("v1"));

    auto* list = window.findChild<CertificateListWidget*>();
    QVERIFY(list != nullptr);
    QSignalSpy spy(list, &CertificateListWidget::certificatesChanged);

    // Any reload emits the signal the badge follows.
    list->setVesselId(QStringLiteral("v1"));

    QVERIFY(spy.count() > 0);
    QCOMPARE(certificatesRowText(window), QStringLiteral("Certificates (1)"));
}

QTEST_MAIN(TestAlerts)
#include "tst_Alerts.moc"
