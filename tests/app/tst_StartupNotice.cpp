#include "app/IModule.h"
#include "app/MainWindow.h"
#include "app/ModuleRegistry.h"
#include "core/AppSettingRepository.h"
#include "core/BackupSettings.h"
#include "core/BackupStatusLine.h"
#include "core/InstallationContext.h"
#include "core/MigrationRunner.h"
#include "core/VesselRepository.h"

#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QSqlDatabase>
#include <QTemporaryDir>
#include <QtTest>

// **documents-discoverability-spec.md §7: the startup line about the
// automatic backup.**
//
// §1 records what was wrong with it: "Automatic backup did not run — see
// Settings" appeared at every start, said nothing about why, and left the
// reader to find the section themselves. So there are two things to test —
// the sentence, which is pure, and the link, which has to arrive somewhere.
class TestStartupNotice : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // The sentence.
    void todaysBackupSaysNothingAtAll();
    void aBackupThatWasWrittenSaysWhereWithNoLink();
    void aFolderThatWasNeverChosenIsSaidSo();
    void aFolderThatIsNotThereIsNamed();
    void anotherFailureUsesTheFirstLineOfItsOwnReason();

    // The link.
    void theNoticeCarriesALinkBesideTheNodeLine();
    void pressingTheLinkOpensSettingsAtTheDatabaseBackupSection();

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

void TestStartupNotice::init()
{
    m_connectionName = QStringLiteral("notice_%1").arg(QTest::currentTestFunction());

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

void TestStartupNotice::cleanup()
{
    {
        QSqlDatabase db = database();
        if (db.isOpen()) {
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(m_connectionName);
    BackupSettings::setSettingsFileOverride(QString());
}

void TestStartupNotice::todaysBackupSaysNothingAtAll()
{
    // The ordinary morning. §1: the old line appeared every start; a line
    // about something that worked is a line people stop reading.
    const BackupStatusLine::Line line = BackupStatusLine::forOutcome(
        AutomaticBackup::Outcome::AlreadyDoneToday, m_dataFolder.path(), QString(), QString());

    QVERIFY(line.isEmpty());
    QVERIFY(!line.hasLink());
}

void TestStartupNotice::aBackupThatWasWrittenSaysWhereWithNoLink()
{
    const QString saved =
        QDir(m_dataFolder.path()).filePath(QStringLiteral("ship-management.OFFICE.2026-12-04.db"));
    const BackupStatusLine::Line line = BackupStatusLine::forOutcome(
        AutomaticBackup::Outcome::Saved, m_dataFolder.path(), saved, QString());

    QVERIFY(!line.isEmpty());
    QVERIFY2(line.text.contains(QDir::toNativeSeparators(saved)), qPrintable(line.text));
    QVERIFY2(!line.hasLink(), "a line that reports a success has nowhere useful to go");
}

void TestStartupNotice::aFolderThatWasNeverChosenIsSaidSo()
{
    // §7: the line gives the reason. This is the commonest one on a fresh
    // installation, and it is not a failure so much as something not set up.
    const BackupStatusLine::Line line = BackupStatusLine::forOutcome(
        AutomaticBackup::Outcome::NoFolder, QString(), QString(), QString());

    QVERIFY2(line.text.contains(QStringLiteral("no backup folder has been chosen")),
             qPrintable(line.text));
    QVERIFY2(line.hasLink(), "§7: and a link to the place that fixes it");
    QCOMPARE(line.linkText, QStringLiteral("Open Settings"));
}

void TestStartupNotice::aFolderThatIsNotThereIsNamed()
{
    // The unplugged drive. The folder is what makes the reason useful, so
    // §7 asks for it by name.
    const QString gone =
        QDir(m_dataFolder.path()).filePath(QStringLiteral("not-mounted/backups"));
    const BackupStatusLine::Line line =
        BackupStatusLine::forOutcome(AutomaticBackup::Outcome::Failed, gone, QString(),
                                     QStringLiteral("The backup folder is not available.\n\n"
                                                    "Choose another folder in Settings."));

    QVERIFY2(line.text.contains(QStringLiteral("is not available")), qPrintable(line.text));
    QVERIFY2(line.text.contains(QDir::toNativeSeparators(gone)), qPrintable(line.text));
    QVERIFY(line.hasLink());
}

void TestStartupNotice::anotherFailureUsesTheFirstLineOfItsOwnReason()
{
    // A full disk, a file locked by a sync client: the folder is there, so
    // the line falls back to the first line of what AutomaticBackup said —
    // never the whole three-line dialog sentence.
    const BackupStatusLine::Line line = BackupStatusLine::forOutcome(
        AutomaticBackup::Outcome::Failed, m_dataFolder.path(), QString(),
        QStringLiteral("there was not enough room on the disk\n\nFree some space and try again."));

    QVERIFY2(line.text.contains(QStringLiteral("not enough room on the disk")),
             qPrintable(line.text));
    QVERIFY2(!line.text.contains(QStringLiteral("Free some space")),
             qPrintable(QStringLiteral("a status bar holds one line: %1").arg(line.text)));
}

void TestStartupNotice::theNoticeCarriesALinkBesideTheNodeLine()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());

    // Nothing to say, nothing shown: the label is not even made.
    QVERIFY(window.findChild<QLabel*>(QStringLiteral("startupNoticeLabel")) == nullptr);

    const BackupStatusLine::Line line = BackupStatusLine::forOutcome(
        AutomaticBackup::Outcome::NoFolder, QString(), QString(), QString());
    window.showStartupNotice(line.text, line.linkText);

    auto* label = window.findChild<QLabel*>(QStringLiteral("startupNoticeLabel"));
    QVERIFY(label != nullptr);

    // §1's complaint answered: the reason is in the line, and the words are
    // a real link rather than the advice "see Settings".
    QVERIFY2(label->text().contains(QStringLiteral("no backup folder has been chosen")),
             qPrintable(label->text()));
    QVERIFY2(label->text().contains(QStringLiteral("<a href=\"backup\">Open Settings</a>")),
             qPrintable(label->text()));
    QVERIFY2(label->text().contains(QStringLiteral("OFFICE")),
             qPrintable(QStringLiteral("the node line it is added to: %1").arg(label->text())));
}

void TestStartupNotice::pressingTheLinkOpensSettingsAtTheDatabaseBackupSection()
{
    QSqlDatabase              db      = database();
    const InstallationContext context = officeContext();
    VesselRepository          vessels(db, context);
    AppSettingRepository      appSettings(db);
    ModuleRegistry            registry(db, context);

    MainWindow window(context, vessels, appSettings, registry, db, m_dataFolder.path());
    window.showStartupNotice(QStringLiteral("Automatic backup did not run — no backup folder "
                                            "has been chosen."),
                             QStringLiteral("Open Settings"));

    auto* sections = window.findChild<QComboBox*>(QStringLiteral("sectionSelector"));
    QVERIFY(sections != nullptr);
    sections->setCurrentIndex(0); // Vessels: somewhere else to start from
    QCOMPARE(sections->currentIndex(), 0);

    auto* label = window.findChild<QLabel*>(QStringLiteral("startupNoticeLabel"));
    QVERIFY(label != nullptr);

    // The press itself. A QLabel announces a clicked link with
    // linkActivated, and a signal is an invokable method, so this is the
    // click without a mouse.
    QVERIFY(QMetaObject::invokeMethod(label, "linkActivated",
                                      Q_ARG(QString, QStringLiteral("backup"))));

    // §7: "links to Settings → Database backup". Settings is the last entry
    // of the drop-down, after the modules.
    QCOMPARE(sections->currentIndex(), sections->count() - 1);
    QCOMPARE(sections->currentText(), QStringLiteral("Settings"));

    // And the section itself is on screen rather than merely existing.
    auto* group = window.findChild<QGroupBox*>(QStringLiteral("databaseBackupGroup"));
    QVERIFY(group != nullptr);
    QVERIFY2(group->isVisibleTo(&window), "the backup section is what Settings is showing");
}

QTEST_MAIN(TestStartupNotice)
#include "tst_StartupNotice.moc"
