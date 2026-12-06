#include "app/MainWindow.h"
#include "app/ModuleRegistry.h"
#include "app/VesselEditForm.h"
#include "app/VesselListWidget.h"
#include "core/BackupSettings.h"
#include "core/AppSettingRepository.h"
#include "core/InstallationContext.h"
#include "core/MigrationRunner.h"
#include "core/Vessel.h"
#include "core/VesselRepository.h"
#include "modules/certificates/ui/CertificateListWidget.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTableWidget>
#include <QTimer>
#include <QTemporaryDir>
#include <QtTest>

// certificate-crud-spec §8.5 items 11 and 12: the fleet changing while the
// application is running, and the toolbar selector noticing.
class TestVesselSelectorRefresh : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void vesselsChangedFiresAfterASuccessfulAdd();
    void vesselsChangedFiresAfterASuccessfulEdit();
    void vesselsChangedDoesNotFireWhenTheDialogIsCancelled();
    void selectorGainsANewVesselWithoutARestart();
    void selectorKeepsItsSelectionByIdAcrossARefresh();

    // vessel-archive-spec §4 and §8: archiving the vessel that is currently
    // on screen. The path already exists — this proves it still fires once
    // archive() is a thing that can happen.
    void archivingTheSelectedVesselEmptiesTheCertificatesScreen();
    void archivingAVesselRemovesItFromTheSelector();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }
    QString      seedVessel(const QString& id, const QString& name, const QString& imo);

    static InstallationContext officeContext()
    {
        InstallationRecord record;
        record.id     = QStringLiteral("install-office");
        record.mode   = InstallationMode::Office;
        record.nodeId = QStringLiteral("OFFICE");
        return InstallationContext(record);
    }

    // Fills whichever modal vessel dialog is open and closes it the given way.
    // The dialog runs its own event loop, so this has to happen from a timer
    // scheduled before the click that opens it.
    static void answerVesselDialog(const QString& name, const QString& imo, bool accept)
    {
        QTimer::singleShot(0, [name, imo, accept]() {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (dialog == nullptr) {
                return;
            }
            if (auto* form = dialog->findChild<VesselEditForm*>()) {
                Vessel vessel = form->vessel(); // keeps the id when editing
                vessel.name      = name;
                vessel.imoNumber = imo;
                form->setVessel(vessel);
            }
            if (accept) {
                dialog->accept();
            } else {
                dialog->reject();
            }
        });
    }

    // MainWindow now builds the Settings page's database-backup section
    // (database-backup-spec §3), which needs somewhere the live database
    // could be and settings of its own. Both throwaway: no test may touch
    // the real data folder or the real settings (CLAUDE.md §10.1).
    QString       m_connectionName;
    QTemporaryDir m_dataFolder;
    QTemporaryDir m_settingsFolder;
};

void TestVesselSelectorRefresh::init()
{
    m_connectionName = QStringLiteral("selrefresh_%1").arg(QTest::currentTestFunction());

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

void TestVesselSelectorRefresh::cleanup()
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

QString TestVesselSelectorRefresh::seedVessel(const QString& id,
                                              const QString& name,
                                              const QString& imo)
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

void TestVesselSelectorRefresh::vesselsChangedFiresAfterASuccessfulAdd()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);

    VesselListWidget widget(vessels, db, context);
    QSignalSpy       spy(&widget, &VesselListWidget::vesselsChanged);

    auto* addButton = widget.findChildren<QPushButton*>().value(0);
    QVERIFY(addButton != nullptr);

    answerVesselDialog(QStringLiteral("MV Added"), QStringLiteral("9074729"), /*accept=*/true);
    addButton->click();

    QCOMPARE(spy.count(), 1);

    QList<Vessel> fleet;
    QVERIFY(vessels.list(&fleet));
    QCOMPARE(fleet.size(), 1);
}

void TestVesselSelectorRefresh::vesselsChangedFiresAfterASuccessfulEdit()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));

    VesselListWidget widget(vessels, db, context);
    QSignalSpy       spy(&widget, &VesselListWidget::vesselsChanged);

    auto* table = widget.findChild<QTableWidget*>();
    QVERIFY(table != nullptr);
    QCOMPARE(table->rowCount(), 1);

    answerVesselDialog(QStringLiteral("MV Renamed"), QStringLiteral("9074729"), /*accept=*/true);
    // Editing is normally reached by double-clicking a row; invoking the
    // table's own signal is the same entry point without a mouse.
    QMetaObject::invokeMethod(table, "itemDoubleClicked",
                              Q_ARG(QTableWidgetItem*, table->item(0, 0)));

    QCOMPARE(spy.count(), 1);

    QList<Vessel> fleet;
    QVERIFY(vessels.list(&fleet));
    QCOMPARE(fleet.first().name, QStringLiteral("MV Renamed"));
}

void TestVesselSelectorRefresh::vesselsChangedDoesNotFireWhenTheDialogIsCancelled()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);

    VesselListWidget widget(vessels, db, context);
    QSignalSpy       spy(&widget, &VesselListWidget::vesselsChanged);

    auto* addButton = widget.findChildren<QPushButton*>().value(0);
    answerVesselDialog(QStringLiteral("MV Discarded"), QStringLiteral("9074729"),
                       /*accept=*/false);
    addButton->click();

    QCOMPARE(spy.count(), 0);

    QList<Vessel> fleet;
    QVERIFY(vessels.list(&fleet));
    QVERIFY(fleet.isEmpty());
}

void TestVesselSelectorRefresh::selectorGainsANewVesselWithoutARestart()
{
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));

    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    ModuleRegistry            registry(db, context);

    AppSettingRepository appSettings(db);
    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    auto* selector = window.findChild<QComboBox*>(QStringLiteral("vesselSelector"));
    QVERIFY(selector != nullptr);
    QCOMPARE(selector->count(), 1);

    auto* list = window.findChild<VesselListWidget*>();
    QVERIFY(list != nullptr);
    auto* addButton = list->findChildren<QPushButton*>().value(0);
    QVERIFY(addButton != nullptr);

    answerVesselDialog(QStringLiteral("MV Bravo"), QStringLiteral("9319466"), /*accept=*/true);
    addButton->click();

    // The whole point: no restart in between.
    QCOMPARE(selector->count(), 2);
}

void TestVesselSelectorRefresh::selectorKeepsItsSelectionByIdAcrossARefresh()
{
    // "MV Zulu" sorts last now and second after "MV Bravo" is inserted, so a
    // refresh that restored the selection by position would land on the wrong
    // vessel.
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedVessel(QStringLiteral("v2"), QStringLiteral("MV Zulu"), QStringLiteral("9319466"));

    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    ModuleRegistry            registry(db, context);

    AppSettingRepository appSettings(db);
    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    auto* selector = window.findChild<QComboBox*>(QStringLiteral("vesselSelector"));
    QVERIFY(selector != nullptr);
    QCOMPARE(selector->count(), 2);

    const int zuluIndex = selector->findData(QStringLiteral("v2"));
    QCOMPARE(zuluIndex, 1);
    selector->setCurrentIndex(zuluIndex);

    auto* list      = window.findChild<VesselListWidget*>();
    auto* addButton = list->findChildren<QPushButton*>().value(0);
    answerVesselDialog(QStringLiteral("MV Bravo"), QStringLiteral("9247455"), /*accept=*/true);
    addButton->click();

    QCOMPARE(selector->count(), 3);
    // Still MV Zulu, even though it has moved from position 1 to position 2.
    QCOMPARE(selector->currentData().toString(), QStringLiteral("v2"));
    QCOMPARE(selector->currentIndex(), 2);
    QVERIFY(selector->currentText().contains(QStringLiteral("Zulu")));
}

void TestVesselSelectorRefresh::archivingTheSelectedVesselEmptiesTheCertificatesScreen()
{
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedVessel(QStringLiteral("v2"), QStringLiteral("MV Zulu"), QStringLiteral("9319466"));

    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    ModuleRegistry            registry(db, context);

    AppSettingRepository appSettings(db);
    MainWindow           window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    auto* selector = window.findChild<QComboBox*>(QStringLiteral("vesselSelector"));
    QVERIFY(selector != nullptr);
    auto* certificates = window.findChild<CertificateListWidget*>();
    QVERIFY(certificates != nullptr);

    // Looking at MV Zulu, the way a user would be.
    const int zuluIndex = selector->findData(QStringLiteral("v2"));
    QVERIFY(zuluIndex >= 0);
    selector->setCurrentIndex(zuluIndex);
    QCOMPARE(certificates->vesselId(), QStringLiteral("v2"));

    // Archive the very vessel on screen, through the repository, then tell
    // the screen the fleet changed — exactly what VesselListWidget does.
    QVERIFY2(vessels.archive(QStringLiteral("v2")), qPrintable(vessels.errorString()));
    auto* list = window.findChild<VesselListWidget*>();
    QVERIFY(list != nullptr);
    emit list->vesselsChanged();

    // The selection is gone and the certificates screen has been pointed at
    // nothing, rather than left showing an archived vessel's data.
    QCOMPARE(selector->count(), 1);
    QCOMPARE(selector->currentIndex(), -1);
    QCOMPARE(certificates->vesselId(), QString());

    // And it comes back, still selectable, after a restore.
    QVERIFY2(vessels.restore(QStringLiteral("v2")), qPrintable(vessels.errorString()));
    emit list->vesselsChanged();
    QCOMPARE(selector->count(), 2);
    QVERIFY(selector->findData(QStringLiteral("v2")) >= 0);
}

void TestVesselSelectorRefresh::archivingAVesselRemovesItFromTheSelector()
{
    seedVessel(QStringLiteral("v1"), QStringLiteral("MV Alpha"), QStringLiteral("9074729"));
    seedVessel(QStringLiteral("v2"), QStringLiteral("MV Zulu"), QStringLiteral("9319466"));

    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    ModuleRegistry            registry(db, context);

    AppSettingRepository appSettings(db);
    MainWindow           window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    auto* selector = window.findChild<QComboBox*>(QStringLiteral("vesselSelector"));
    QCOMPARE(selector->count(), 2);

    auto* list = window.findChild<VesselListWidget*>();
    QVERIFY(list != nullptr);
    QSignalSpy spy(list, &VesselListWidget::vesselsChanged);

    // Driven through the screen's own button rather than the repository, so
    // this covers the wiring too: select the row, press Archive, answer Yes.
    auto* table = list->findChild<QTableWidget*>();
    QVERIFY(table != nullptr);
    QCOMPARE(table->rowCount(), 2);
    table->selectRow(0);

    const QList<QPushButton*> buttons = list->findChildren<QPushButton*>();
    QVERIFY(buttons.size() >= 2);
    QPushButton* actionButton = buttons.value(1);
    QVERIFY(actionButton != nullptr);
    QVERIFY(actionButton->isEnabled());

    // The confirmation is modal, so it is answered from a timer the same way
    // the vessel dialog is above.
    QTimer::singleShot(0, []() {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (box != nullptr) {
            box->button(QMessageBox::Yes)->click();
        }
    });
    actionButton->click();

    QCOMPARE(spy.count(), 1);
    QCOMPARE(selector->count(), 1);
}

QTEST_MAIN(TestVesselSelectorRefresh)
#include "tst_VesselSelectorRefresh.moc"
