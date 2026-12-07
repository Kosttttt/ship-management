#include "app/IModule.h"
#include "app/MainWindow.h"
#include "app/ModuleRegistry.h"
#include "core/AppSettingRepository.h"
#include "core/BackupSettings.h"
#include "core/InstallationContext.h"
#include "core/MigrationRunner.h"
#include "core/VesselRepository.h"

#include <QComboBox>
#include <QSqlDatabase>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QtTest>

// **The window must fit the screen** (step4-followups-spec.md §2).
//
// What the developer saw: in a page's editor, Save and Cancel sit below the
// bottom of the screen even with the window maximised, and the window's
// height cannot be reduced.
//
// A window cannot be made smaller than its minimum size hint, and a
// QStackedWidget's minimum height is the **largest** minimum of its pages.
// So one page that insists on being 900 pixels tall makes the whole
// application 900 pixels tall on every screen — including the ones where the
// developer was looking for a Save button.
//
// This suite measures that, page by page, so a failure names the page that
// did it rather than saying "the window is too tall".
class TestWindowFits : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theWindowFitsASmallScreen();
    void noStackedPageInsistsOnMoreThanTheWindowMay();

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

    QString       m_connectionName;
    QTemporaryDir m_dataFolder;
    QTemporaryDir m_settingsFolder;
};

namespace {

// §2's rule: "the main window's minimum height is ≤ 700 px whatever module
// is shown". Chosen so the window still fits a 1366 × 768 laptop — the
// smallest screen this application is expected to run on — with room for a
// taskbar and a title bar.
constexpr int kMaximumMinimumHeight = 700;

} // namespace

void TestWindowFits::init()
{
    m_connectionName = QStringLiteral("fits_%1").arg(QTest::currentTestFunction());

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

void TestWindowFits::cleanup()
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

void TestWindowFits::theWindowFitsASmallScreen()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    // The whole window, with every section built — which is how the
    // application runs, and why one tall page is everybody's problem.
    const int minimum = window.minimumSizeHint().height();
    QVERIFY2(minimum <= kMaximumMinimumHeight,
             qPrintable(QStringLiteral("the window cannot be made shorter than %1 px, which is "
                                       "more than the %2 px §2 allows")
                            .arg(minimum)
                            .arg(kMaximumMinimumHeight)));
}

void TestWindowFits::noStackedPageInsistsOnMoreThanTheWindowMay()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    auto* pages    = window.findChild<QStackedWidget*>();
    auto* sections = window.findChild<QComboBox*>(QStringLiteral("sectionSelector"));
    QVERIFY(pages != nullptr);
    QVERIFY(sections != nullptr);
    QCOMPARE(pages->count(), sections->count());

    // Page by page, named by the drop-down entry it belongs to, so that a
    // failure says *which* screen is the tall one. The window itself needs a
    // header above the stack, so a page gets rather less than the window's
    // whole allowance; 600 px leaves 100 for the header and the status bar.
    constexpr int kMaximumPageHeight = 600;

    QStringList offenders;
    for (int index = 0; index < pages->count(); ++index) {
        const int height = pages->widget(index)->minimumSizeHint().height();
        if (height > kMaximumPageHeight) {
            offenders.append(QStringLiteral("%1: %2 px")
                                 .arg(sections->itemText(index))
                                 .arg(height));
        }
    }

    QVERIFY2(offenders.isEmpty(),
             qPrintable(QStringLiteral("these screens insist on being taller than %1 px, so the "
                                       "whole window is too (§2 — make them scroll):\n%2")
                            .arg(kMaximumPageHeight)
                            .arg(offenders.join(QStringLiteral("\n")))));
}

QTEST_MAIN(TestWindowFits)
#include "tst_WindowFits.moc"
