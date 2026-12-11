#include "app/MainWindow.h"
#include "app/IModule.h"
#include "app/ModuleRegistry.h"
#include "app/SettingsPage.h"
#include "app/StartupNoticeBar.h"
#include "core/AppSettingRepository.h"
#include "core/BackupSettings.h"
#include "core/InstallationContext.h"
#include "core/MigrationRunner.h"
#include "core/VesselRepository.h"

#include <QComboBox>
#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>
#include <QSqlDatabase>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QtTest>

// **Settings in tabs** (step4-followups-spec.md §3).
//
// The developer's screenshot showed every section of Settings squeezed into
// one column: the Choose buttons, the vessel-type list and the backup buttons
// cut in half and unusable. The same column was why the whole window could
// not be made shorter than 887 pixels (§2, tst_WindowFits).
//
// So: four tabs, each inside a scroll area, the last one remembered, and the
// startup line's backup link landing on the backup tab.
// A module that exists only here, so this test says what the *interface*
// does rather than what today's two modules happen to do.
class FakeModule : public IModule
{
public:
    FakeModule(QString id, QString name, bool hasSettings)
        : m_id(std::move(id))
        , m_name(std::move(name))
        , m_hasSettings(hasSettings)
    {
    }

    QString id() const override { return m_id; }
    QString displayName() const override { return m_name; }
    QIcon   icon() const override { return {}; }

    QWidget* createMainWidget(QWidget* parent) override { return new QWidget(parent); }

    QList<Migration>      migrations() const override { return {}; }
    QList<AlertProvider*> alertProviders() override { return {}; }

    QWidget* createSettingsPage(QWidget* parent) override
    {
        if (!m_hasSettings) {
            return nullptr;
        }
        auto* page = new QWidget(parent);
        page->setObjectName(QStringLiteral("fakeModuleSettings"));
        return page;
    }

private:
    QString m_id;
    QString m_name;
    bool    m_hasSettings = false;
};

class TestSettingsTabs : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void thereAreFourTabsInTheOrderTheSpecGives();
    void aTabScrollsRatherThanSqueezingItsContents();
    void theLastTabUsedIsRemembered();
    void theBackupLinkOpensTheBackupTab();

    // documents-editor-fixes-spec.md §3.5: a module may add a tab of its own,
    // and one that has nothing to add changes nothing.
    void aModuleAddsItsOwnTabAfterTheCoreOnes();
    void aModuleWithNoSettingsAddsNothing();

private:
    static InstallationContext officeContext()
    {
        InstallationRecord record;
        record.id     = QStringLiteral("install-office");
        record.mode   = InstallationMode::Office;
        record.nodeId = QStringLiteral("OFFICE");
        return InstallationContext(record);
    }

    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString settingsFile() const
    {
        return m_settingsFolder.filePath(QStringLiteral("ui.ini"));
    }

    QString       m_connectionName;
    QTemporaryDir m_dataFolder;
    QTemporaryDir m_settingsFolder;
};

void TestSettingsTabs::init()
{
    m_connectionName = QStringLiteral("tabs_%1").arg(QTest::currentTestFunction());

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(QStringLiteral(":memory:"));
    QVERIFY(db.open());

    MigrationRunner runner(db, QStringLiteral(":/migrations"));
    QVERIFY2(runner.run(), qPrintable(runner.errorString()));

    QVERIFY(m_dataFolder.isValid());
    QVERIFY(m_settingsFolder.isValid());

    // Never the developer's own settings (CLAUDE.md §10.1) — both the backup
    // section's store and the remembered tab.
    BackupSettings::setSettingsFileOverride(settingsFile());
    SettingsPage::setSettingsFileOverride(settingsFile());
}

void TestSettingsTabs::cleanup()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName);
        if (db.isOpen()) {
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(m_connectionName);
    BackupSettings::setSettingsFileOverride(QString());
    SettingsPage::setSettingsFileOverride(QString());
}

// **documents-editor-fixes-spec.md §3.5.** The developer went looking for the
// document owner departments and change types in Settings, beside the vessel
// types, and did not find them: they were behind Documents' own ⋯ → Lists…
// because document-control-register-spec.md §4 kept a module's settings
// inside the module, so that adding a module needed no change in the shell.
//
// Both can be true. Settings asks every module whether it has a page; one
// that has not is not changed and is named nowhere in the shell.
void TestSettingsTabs::aModuleAddsItsOwnTabAfterTheCoreOnes()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);

    FakeModule withSettings(QStringLiteral("widgets"), QStringLiteral("Widgets"),
                            /*hasSettings=*/true);
    SettingsPage page(appSettings, vessels, db, context, m_dataFolder.path(),
                      {&withSettings});

    QTabWidget* tabs = page.tabs();
    QVERIFY(tabs != nullptr);

    // After the four core tabs: those are about the installation, and a
    // module's are about the module.
    QCOMPARE(tabs->count(), 5);
    QCOMPARE(tabs->tabText(4), QStringLiteral("Widgets"));

    // Named from the module's own id, so a test and a later screenshot can
    // find it without counting.
    QVERIFY(page.findChild<QScrollArea*>(QStringLiteral("widgetsSettingsTab")) != nullptr);

    // In a scroll area like every other tab (§2's rule), so a module cannot
    // make the window taller than a laptop screen.
    QVERIFY(qobject_cast<QScrollArea*>(tabs->widget(4)) != nullptr);
}

void TestSettingsTabs::aModuleWithNoSettingsAddsNothing()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);

    // Certificates is this module: it overrides nothing and notices no
    // difference (CLAUDE.md §7).
    FakeModule quiet(QStringLiteral("certificates"), QStringLiteral("Certificates"),
                     /*hasSettings=*/false);
    SettingsPage page(appSettings, vessels, db, context, m_dataFolder.path(), {&quiet});

    QCOMPARE(page.tabs()->count(), 4);
    QVERIFY(page.findChild<QScrollArea*>(QStringLiteral("certificatesSettingsTab")) == nullptr);
}

void TestSettingsTabs::thereAreFourTabsInTheOrderTheSpecGives()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);

    SettingsPage page(appSettings, vessels, db, context, m_dataFolder.path(), {});

    QTabWidget* tabs = page.tabs();
    QVERIFY(tabs != nullptr);
    QCOMPARE(tabs->count(), 4);
    QCOMPARE(tabs->tabText(0), QStringLiteral("Alerts"));
    QCOMPARE(tabs->tabText(1), QStringLiteral("Attachment folders"));
    QCOMPARE(tabs->tabText(2), QStringLiteral("Vessel types"));
    QCOMPARE(tabs->tabText(3), QStringLiteral("Database backup"));

    // §3: "each tab is its own page inside a QScrollArea, so nothing is ever
    // squeezed". Asked of every tab, because the one that was forgotten is
    // the one that would be squeezed.
    for (int index = 0; index < tabs->count(); ++index) {
        QVERIFY2(qobject_cast<QScrollArea*>(tabs->widget(index)) != nullptr,
                 qPrintable(QStringLiteral("tab '%1' is not in a scroll area")
                                .arg(tabs->tabText(index))));
    }

    // Alerts keeps its own Save and Discard changes; they belong only to the
    // thresholds (§3).
    QVERIFY(page.findChild<QWidget*>(QStringLiteral("saveSettingsButton")) != nullptr);
    QVERIFY(page.findChild<QWidget*>(QStringLiteral("discardSettingsButton")) != nullptr);
}

void TestSettingsTabs::aTabScrollsRatherThanSqueezingItsContents()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);

    SettingsPage page(appSettings, vessels, db, context, m_dataFolder.path(), {});
    QTabWidget*  tabs = page.tabs();

    // A tab given less room than its page needs. The old behaviour was to
    // shrink the page — half-drawn buttons — and the new one is to scroll.
    page.resize(700, 240);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));

    auto* scroller = qobject_cast<QScrollArea*>(tabs->widget(3)); // Database backup
    QVERIFY(scroller != nullptr);
    QWidget* inner = scroller->widget();
    QVERIFY(inner != nullptr);

    // The page keeps the height it asked for…
    QVERIFY2(inner->height() >= inner->minimumSizeHint().height(),
             "the page was squeezed below the size it asked for");

    // …and the scroll bar is what gives the reader the rest of it. Only
    // asserted when the page really is taller than the room it was given, so
    // this does not depend on a particular font size.
    if (inner->height() > scroller->viewport()->height()) {
        QVERIFY2(scroller->verticalScrollBar()->maximum() > 0,
                 "a page taller than its tab must scroll");
    }
}

void TestSettingsTabs::theLastTabUsedIsRemembered()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);

    {
        SettingsPage page(appSettings, vessels, db, context, m_dataFolder.path(), {});
        QCOMPARE(page.tabs()->currentIndex(), 0); // nothing remembered yet
        page.tabs()->setCurrentIndex(2);          // Vessel types
    }

    // A second page, as if the application had been restarted.
    SettingsPage again(appSettings, vessels, db, context, m_dataFolder.path(), {});
    QCOMPARE(again.tabs()->currentIndex(), 2);
    QCOMPARE(again.tabs()->tabText(again.tabs()->currentIndex()),
             QStringLiteral("Vessel types"));
}

void TestSettingsTabs::theBackupLinkOpensTheBackupTab()
{
    // documents-discoverability-spec.md §7's link, now landing on a tab
    // rather than scrolling down a long page (§3).
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path(), {});
    window.showStartupNotice(QStringLiteral("The daily backup did not run."),
                             QStringLiteral("Open Settings"));

    auto* notice = window.findChild<StartupNoticeBar*>();
    QVERIFY(notice != nullptr);

    auto* sections = window.findChild<QComboBox*>(QStringLiteral("sectionSelector"));
    auto* tabs     = window.findChild<QTabWidget*>(QStringLiteral("settingsTabs"));
    QVERIFY(sections != nullptr);
    QVERIFY(tabs != nullptr);

    // Somewhere else entirely to begin with, and on a different tab, so that
    // landing on the right one is this call's doing.
    sections->setCurrentIndex(0);
    tabs->setCurrentIndex(0);

    window.showDatabaseBackupSettings();

    QCOMPARE(sections->currentIndex(), sections->count() - 1); // Settings
    QCOMPARE(tabs->tabText(tabs->currentIndex()), QStringLiteral("Database backup"));
}

QTEST_MAIN(TestSettingsTabs)
#include "tst_SettingsTabs.moc"
