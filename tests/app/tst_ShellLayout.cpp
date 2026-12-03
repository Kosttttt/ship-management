#include "app/IModule.h"
#include "app/MainWindow.h"
#include "app/ModuleRegistry.h"
#include "core/AppSettingRepository.h"
#include "core/BackupSettings.h"
#include "core/InstallationContext.h"
#include "core/MigrationRunner.h"
#include "core/VesselRepository.h"

#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QStackedWidget>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

// The window header after documents-layout-spec.md §2.2: the section
// drop-down, which sections show the vessel selector, and which module's own
// widget is in the header.
//
// The sections themselves — that they are the same ones the sidebar listed,
// in the same order — stay in tst_ModuleRegistry, which has always been the
// suite about what the shell exposes. This one is about what the header does
// as the section changes.
class TestShellLayout : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theVesselSelectorIsShownForCertificatesAndHiddenForDocuments();
    void theVesselSelectorIsHiddenOnVesselsAndSettings();
    void documentsContributesItsSearchBoxToTheHeader();
    void certificatesContributesNothingAndIsNotChanged();
    void theSectionDropDownSwitchesTheScreen();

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

    // The drop-down index of the module whose id is `id`, or -1.
    static int sectionOf(ModuleRegistry& registry, const QString& id);

    QString       m_connectionName;
    QTemporaryDir m_dataFolder;
    QTemporaryDir m_settingsFolder;
};

int TestShellLayout::sectionOf(ModuleRegistry& registry, const QString& id)
{
    const QList<IModule*> modules = registry.modules();
    for (int index = 0; index < modules.size(); ++index) {
        if (modules.at(index)->id() == id) {
            return index + 1; // entry 0 is Vessels, which is core and not a module
        }
    }
    return -1;
}

void TestShellLayout::init()
{
    m_connectionName = QStringLiteral("shell_%1").arg(QTest::currentTestFunction());

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(QStringLiteral(":memory:"));
    QVERIFY(db.open());

    MigrationRunner runner(db, QStringLiteral(":/migrations"));
    QVERIFY2(runner.run(), qPrintable(runner.errorString()));

    QVERIFY(m_dataFolder.isValid());
    QVERIFY(m_settingsFolder.isValid());
    // Never the real settings file (CLAUDE.md §10.1).
    BackupSettings::setSettingsFileOverride(
        m_settingsFolder.filePath(QStringLiteral("%1.ini").arg(QTest::currentTestFunction())));
}

void TestShellLayout::cleanup()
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

void TestShellLayout::theVesselSelectorIsShownForCertificatesAndHiddenForDocuments()
{
    // §2.2: shown only for a section that uses it. Certificates is
    // per-vessel; Documents says `usesVesselSelector() == false`, because its
    // spaces already say which vessel a page belongs to.
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    auto* sections = window.findChild<QComboBox*>(QStringLiteral("sectionSelector"));
    auto* selector = window.findChild<QComboBox*>(QStringLiteral("vesselSelector"));
    QVERIFY(sections != nullptr);
    QVERIFY(selector != nullptr);

    const int certificates = sectionOf(registry, QStringLiteral("certificates"));
    const int documents    = sectionOf(registry, QStringLiteral("documents"));
    QVERIFY(certificates > 0);
    QVERIFY(documents > 0);

    sections->setCurrentIndex(certificates);
    QVERIFY2(selector->isVisibleTo(&window), "certificates are per vessel");

    sections->setCurrentIndex(documents);
    QVERIFY2(!selector->isVisibleTo(&window), "documents are per space, not per vessel");

    // Back again, so this is about the current section rather than about
    // having once visited Documents.
    sections->setCurrentIndex(certificates);
    QVERIFY(selector->isVisibleTo(&window));
}

void TestShellLayout::theVesselSelectorIsHiddenOnVesselsAndSettings()
{
    // Neither is a module, and neither is per-vessel: the fleet list shows
    // every vessel and Settings is one installation's.
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    auto* sections = window.findChild<QComboBox*>(QStringLiteral("sectionSelector"));
    auto* selector = window.findChild<QComboBox*>(QStringLiteral("vesselSelector"));

    sections->setCurrentIndex(0); // Vessels
    QVERIFY(!selector->isVisibleTo(&window));

    sections->setCurrentIndex(sections->count() - 1); // Settings
    QVERIFY(!selector->isVisibleTo(&window));
}

void TestShellLayout::documentsContributesItsSearchBoxToTheHeader()
{
    // §2.2: the module's own widget at the far right of the header, shown
    // only while that module is the current section.
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    auto* area = window.findChild<QWidget*>(QStringLiteral("moduleHeaderArea"));
    QVERIFY(area != nullptr);

    auto* box = area->findChild<QLineEdit*>(QStringLiteral("documentSearchBox"));
    QVERIFY2(box != nullptr, "the Documents search box is in the window header");

    auto*     sections  = window.findChild<QComboBox*>(QStringLiteral("sectionSelector"));
    const int documents = sectionOf(registry, QStringLiteral("documents"));

    sections->setCurrentIndex(0); // Vessels
    QVERIFY2(!box->isVisibleTo(&window), "not shown while another section is current");

    sections->setCurrentIndex(documents);
    QVERIFY(box->isVisibleTo(&window));

    // What is typed survives a trip to another section and back: the box is
    // made once rather than rebuilt per switch.
    box->setText(QStringLiteral("drills"));
    sections->setCurrentIndex(0);
    sections->setCurrentIndex(documents);
    QCOMPARE(box->text(), QStringLiteral("drills"));
}

void TestShellLayout::certificatesContributesNothingAndIsNotChanged()
{
    // §2.2 and CLAUDE.md §7: the two new IModule virtuals are non-pure, and
    // CertificatesModule overrides neither. This asserts the defaults it
    // therefore gets — which is the only way a test can say "that module was
    // not edited" at run time.
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    ModuleRegistry            registry(db, context);

    IModule* certificates = nullptr;
    for (IModule* module : registry.modules()) {
        if (module->id() == QStringLiteral("certificates")) {
            certificates = module;
        }
    }
    QVERIFY(certificates != nullptr);

    QVERIFY2(certificates->usesVesselSelector(), "the default, unoverridden");
    QVERIFY2(certificates->createHeaderWidget(nullptr) == nullptr,
             "the default, unoverridden");
}

void TestShellLayout::theSectionDropDownSwitchesTheScreen()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    auto* sections = window.findChild<QComboBox*>(QStringLiteral("sectionSelector"));
    auto* pages    = window.findChild<QStackedWidget*>();
    QVERIFY(pages != nullptr);

    for (int index = 0; index < sections->count(); ++index) {
        sections->setCurrentIndex(index);
        QCOMPARE(pages->currentIndex(), index);
    }
}

QTEST_MAIN(TestShellLayout)
#include "tst_ShellLayout.moc"
