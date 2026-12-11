// `--data-dir <folder>` — documents-editor-fixes-spec.md §1.
//
// The option exists so that a manual run of the application can never read or
// write the real installation (CLAUDE.md §10.1). That promise is what these
// tests hold it to: the database, the logs and every remembered setting move
// into the named folder, the normal per-user location stays untouched, the
// title says plainly that the data is throwaway, and a folder that cannot be
// used is an error rather than a quiet fall back to the real one.
//
// QStandardPaths::setTestModeEnabled() puts the "normal" location itself in a
// sandbox for the duration, so that "nothing was written there" can be
// asserted without going anywhere near the developer's own data.

#include "app/DataDirectoryOption.h"
#include "app/SettingsPage.h"
#include "core/BackupSettings.h"
#include "core/Database.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QDir>
#include <QFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QDirIterator>
#include <QtTest>

class TestDataDirectoryOption : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void withoutTheOptionNothingMoves();
    void aMissingFolderIsCreated();
    void theDatabaseGoesIntoTheFolder();
    void theSettingsGoIntoTheFolder();
    void theNormalLocationIsNeverTouched();
    void theTitleMarkerNamesTheFolder();
    void aLoneOptionIsAnErrorAndChangesNothing();
    void anEmptyEqualsFormIsAnErrorAndChangesNothing();
    void aFolderThatCannotBeCreatedIsAnErrorAndChangesNothing();
    void writabilityIsAskedOfTheFileSystem();
    void everySettingsHolderIsRedirected();

private:
    QString normalFolder() const;
    void    clearOverrides();
};

QString TestDataDirectoryOption::normalFolder() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

void TestDataDirectoryOption::clearOverrides()
{
    Database::setFolderOverride(QString());
    SettingsPage::setSettingsFileOverride(QString());
    BackupSettings::setSettingsFileOverride(QString());
    DocumentWidgetState::setSettingsFileOverride(QString());
}

void TestDataDirectoryOption::initTestCase()
{
    QCoreApplication::setOrganizationName(QStringLiteral("Ship Management"));
    QCoreApplication::setApplicationName(QStringLiteral("Ship Management System"));

    // Everything QStandardPaths and QSettings would call "normal" now lives in
    // a test sandbox, so the real installation is not even addressable here.
    QStandardPaths::setTestModeEnabled(true);
}

void TestDataDirectoryOption::init()
{
    clearOverrides();
}

void TestDataDirectoryOption::cleanup()
{
    clearOverrides();
}

void TestDataDirectoryOption::withoutTheOptionNothingMoves()
{
    QString       error;
    const QString applied =
        DataDirectoryOption::applyFrom({QStringLiteral("ShipManagement")}, &error);

    QVERIFY(applied.isEmpty());
    QVERIFY(error.isEmpty());
    QCOMPARE(QFileInfo(Database::defaultFilePath()).absolutePath(),
             QDir(normalFolder()).absolutePath());
}

void TestDataDirectoryOption::aMissingFolderIsCreated()
{
    QTemporaryDir parent;
    QVERIFY(parent.isValid());
    const QString wanted = QDir(parent.path()).filePath(QStringLiteral("not/there/yet"));
    QVERIFY(!QDir(wanted).exists());

    QString       error;
    const QString applied = DataDirectoryOption::applyFrom(
        {QStringLiteral("ShipManagement"), QStringLiteral("--data-dir"), wanted}, &error);

    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(QDir(applied).absolutePath(), QDir(wanted).absolutePath());
    QVERIFY(QDir(wanted).exists());
}

void TestDataDirectoryOption::theDatabaseGoesIntoTheFolder()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());

    QString error;
    DataDirectoryOption::applyFrom(
        {QStringLiteral("ShipManagement"),
         QStringLiteral("--data-dir=") + folder.path()},
        &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    const QFileInfo file(Database::defaultFilePath());
    QCOMPARE(QDir(file.absolutePath()).absolutePath(), QDir(folder.path()).absolutePath());

    // main.cpp puts the log folder beside the database, so following the
    // database is enough to move the log too.
    QVERIFY(!QDir(file.absolutePath()).absolutePath().startsWith(
        QDir(normalFolder()).absolutePath()));
}

void TestDataDirectoryOption::theSettingsGoIntoTheFolder()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());

    QString error;
    DataDirectoryOption::applyFrom(
        {QStringLiteral("ShipManagement"), QStringLiteral("--data-dir"), folder.path()},
        &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    // Written through the holders the application itself uses, not through a
    // QSettings built here, so the test proves the holders were redirected.
    BackupSettings::setAutomaticFolder(QStringLiteral("somewhere"));
    DocumentWidgetState::setFoldedState(QStringLiteral("library"), true);

    const QString settingsFile = QDir(folder.path()).filePath(QStringLiteral("settings.ini"));
    QVERIFY2(QFile::exists(settingsFile), qPrintable(settingsFile));

    QSettings written(settingsFile, QSettings::IniFormat);
    QVERIFY(!written.allKeys().isEmpty());
}

void TestDataDirectoryOption::theNormalLocationIsNeverTouched()
{
    // Nothing of the sandboxed "normal" location may come into existence while
    // the option is in force. In the real world this is the folder whose
    // accidental deletion CLAUDE.md §10.1 was written about.
    const QString normal = normalFolder();
    QDir(normal).removeRecursively();
    QVERIFY(!QDir(normal).exists());

    QTemporaryDir folder;
    QVERIFY(folder.isValid());

    QString error;
    DataDirectoryOption::applyFrom(
        {QStringLiteral("ShipManagement"), QStringLiteral("--data-dir"), folder.path()},
        &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    BackupSettings::setAutomaticFolder(QStringLiteral("elsewhere"));
    DocumentWidgetState::setFoldedState(QStringLiteral("library"), true);

    Database database(QStringLiteral("data_directory_option_test"));
    QVERIFY2(database.open(Database::defaultFilePath()), qPrintable(database.errorString()));
    database.close();

    QVERIFY2(!QDir(normal).exists(), qPrintable(normal));
}

void TestDataDirectoryOption::theTitleMarkerNamesTheFolder()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());

    const QString marker = DataDirectoryOption::windowTitleMarker(folder.path());

    QVERIFY(marker.contains(QStringLiteral("THROWAWAY")));
    QVERIFY(marker.contains(QDir::toNativeSeparators(QDir(folder.path()).path())));
}

void TestDataDirectoryOption::aLoneOptionIsAnErrorAndChangesNothing()
{
    QString       error;
    const QString applied = DataDirectoryOption::applyFrom(
        {QStringLiteral("ShipManagement"), QStringLiteral("--data-dir")}, &error);

    QVERIFY(applied.isEmpty());
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("--data-dir")));

    // The point of the error: the caller stops. Had the override been applied
    // or silently skipped, a typed option would open the real installation.
    QCOMPARE(QFileInfo(Database::defaultFilePath()).absolutePath(),
             QDir(normalFolder()).absolutePath());
}

void TestDataDirectoryOption::anEmptyEqualsFormIsAnErrorAndChangesNothing()
{
    QString       error;
    const QString applied = DataDirectoryOption::applyFrom(
        {QStringLiteral("ShipManagement"), QStringLiteral("--data-dir=")}, &error);

    QVERIFY(applied.isEmpty());
    QVERIFY(!error.isEmpty());
    QCOMPARE(QFileInfo(Database::defaultFilePath()).absolutePath(),
             QDir(normalFolder()).absolutePath());
}

void TestDataDirectoryOption::aFolderThatCannotBeCreatedIsAnErrorAndChangesNothing()
{
    QTemporaryDir parent;
    QVERIFY(parent.isValid());

    // A file stands where the folder would go, so it can be neither created
    // nor written to.
    const QString inTheWay = QDir(parent.path()).filePath(QStringLiteral("blocked"));
    QFile         file(inTheWay);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();

    QString       error;
    const QString applied = DataDirectoryOption::applyFrom(
        {QStringLiteral("ShipManagement"), QStringLiteral("--data-dir"),
         QDir(inTheWay).filePath(QStringLiteral("below"))},
        &error);

    QVERIFY(applied.isEmpty());
    QVERIFY(!error.isEmpty());
    QCOMPARE(QFileInfo(Database::defaultFilePath()).absolutePath(),
             QDir(normalFolder()).absolutePath());
}

void TestDataDirectoryOption::writabilityIsAskedOfTheFileSystem()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    QVERIFY(DataDirectoryOption::folderIsWritable(folder.path()));

    // The probe leaves nothing behind.
    QCOMPARE(QDir(folder.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot
                                           | QDir::Hidden)
                 .size(),
             0);

    QVERIFY(!DataDirectoryOption::folderIsWritable(
        QDir(folder.path()).filePath(QStringLiteral("no-such-folder"))));
}

void TestDataDirectoryOption::everySettingsHolderIsRedirected()
{
    // The promise is that *nothing* a run remembers is left in the real
    // store. Two holders are exercised above; this reads the source so that a
    // sixth holder added later cannot be quietly forgotten — the failure
    // names the file whose override is missing.
    QDir sources(QStringLiteral(SHIP_SRC_DIR));
    QVERIFY2(sources.exists(), qPrintable(sources.absolutePath()));

    QStringList holders;
    QDirIterator walk(sources.absolutePath(), {QStringLiteral("*.h")}, QDir::Files,
                      QDirIterator::Subdirectories);
    while (walk.hasNext()) {
        const QString path = walk.next();
        QFile         header(path);
        QVERIFY(header.open(QIODevice::ReadOnly | QIODevice::Text));
        if (QString::fromUtf8(header.readAll())
                .contains(QStringLiteral("setSettingsFileOverride"))) {
            holders.append(QFileInfo(path).completeBaseName());
        }
    }
    QVERIFY2(holders.size() >= 5, qPrintable(holders.join(QStringLiteral(", "))));

    QFile option(sources.filePath(QStringLiteral("app/DataDirectoryOption.cpp")));
    QVERIFY(option.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(option.readAll());

    for (const QString& holder : holders) {
        QVERIFY2(text.contains(holder + QStringLiteral("::setSettingsFileOverride")),
                 qPrintable(QStringLiteral("--data-dir does not redirect %1").arg(holder)));
    }
}

QTEST_MAIN(TestDataDirectoryOption)
#include "tst_DataDirectoryOption.moc"
