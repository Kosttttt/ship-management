#include "app/DataDirectoryOption.h"
#include "app/FirstRunWizard.h"
#include "app/MainWindow.h"
#include "app/ModuleRegistry.h"
#include "core/AutomaticBackup.h"
#include "core/BackupStatusLine.h"
#include "core/BackupSettings.h"
#include "core/Database.h"
#include "core/InstallationContext.h"
#include "core/InstallationRepository.h"
#include "core/AppSettingRepository.h"
#include "core/LookupItemRepository.h"
#include "core/LookupListDefaults.h"
#include "core/Logger.h"
#include "core/MigrationRunner.h"
#include "core/RestoreSwap.h"
#include "core/VesselRepository.h"

#include <QApplication>
#include <QDate>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>

#include <optional>

namespace {

// Where the live database file sits. The same call the database is opened
// with, so a restore swaps files in the right folder by construction rather
// than by a guess — which is the rule the whole backup feature follows
// (database-backup-spec §1, CLAUDE.md §10.1).
QString dataFolder()
{
    return QFileInfo(Database::defaultFilePath()).absolutePath();
}

void startLogging()
{
    // Beside the database rather than asked of QStandardPaths separately, so
    // that `--data-dir` moves the log with the data it describes. For a normal
    // run this is the same folder it has always been.
    const QString logDir = QDir(dataFolder()).filePath(QStringLiteral("logs"));

    QString reason;
    if (!Logger::initialise(logDir, &reason)) {
        // Not fatal: an application that works but cannot write a log file is
        // far more useful than one that refuses to start.
        QMessageBox::warning(nullptr,
                             QObject::tr("Logging unavailable"),
                             QObject::tr("The application will run, but no log file will be "
                                         "written.\n\n%1")
                                 .arg(reason));
    }
}

void showStartupError(const QString& detail)
{
    // Logged before the dialog is shown: a modal dialog blocks until the user
    // answers it, and a user who force-closes the application instead would
    // otherwise leave nothing behind to diagnose.
    qCritical() << "Startup failed:" << detail;
    QMessageBox::critical(nullptr, QObject::tr("Cannot start"), detail);
}

// Opens the database and brings the schema up to date.
bool prepareDatabase(Database& database)
{
    const QString path = Database::defaultFilePath();

    if (!database.open(path)) {
        showStartupError(QObject::tr("The database could not be opened.\n\n%1")
                             .arg(database.errorString()));
        return false;
    }
    qInfo() << "Database opened:" << path;

    MigrationRunner runner(database.connection(), MigrationRunner::compiledInPath());

    // documents-discoverability-spec.md §7: a checked copy of the database
    // before its schema is changed, into the folder the database itself sits
    // in — not a folder guessed from outside the program (CLAUDE.md §10.1).
    // If the copy cannot be made, run() stops before applying anything.
    runner.setBackupFolder(dataFolder());

    if (!runner.run()) {
        showStartupError(QObject::tr("The database could not be brought up to date.\n\n%1")
                             .arg(runner.errorString()));
        return false;
    }

    if (!runner.backupWrittenInLastRun().isEmpty()) {
        qInfo() << "Database copied before updating it:" << runner.backupWrittenInLastRun();
    }

    const QStringList applied = runner.appliedInLastRun();
    if (applied.isEmpty()) {
        qInfo() << "Database schema is already up to date.";
    } else {
        qInfo() << "Applied migrations:" << applied.join(QStringLiteral(", "));
    }
    return true;
}

// first-run-wizard-spec §6. Zero installation rows means first run, and the
// wizard is the only thing allowed to write until one exists.
enum class StartupOutcome { Ready, Cancelled, Failed };

StartupOutcome resolveInstallation(Database& database, InstallationContext* context)
{
    InstallationRepository repository(database.connection());

    std::optional<InstallationRecord> existing;
    if (!repository.load(&existing)) {
        showStartupError(QObject::tr("The installation settings could not be read.\n\n%1")
                             .arg(repository.errorString()));
        return StartupOutcome::Failed;
    }

    if (existing.has_value()) {
        *context = InstallationContext(*existing);
        qInfo() << "Existing installation loaded:" << context->nodeId();
        return StartupOutcome::Ready;
    }

    qInfo() << "No installation row found — running the first-run wizard.";
    FirstRunWizard wizard(repository, database.connection(), dataFolder());
    if (wizard.exec() != QDialog::Accepted) {
        return StartupOutcome::Cancelled;
    }

    *context = InstallationContext(wizard.record());
    return StartupOutcome::Ready;
}

// database-backup-spec §5.3 step 3: before the database is opened, so a
// pending restore is swapped in while nothing is holding either file.
//
// Never fatal. A failure here means the restore did not happen and the
// original database is still in place, which is exactly what should then be
// opened.
void applyPendingRestore()
{
    QString detail;
    switch (RestoreSwap::applyPending(dataFolder(), &detail)) {
    case RestoreSwap::Outcome::NothingPending:
        return;
    case RestoreSwap::Outcome::Restored:
        qInfo() << "Restore completed at startup:" << detail;
        QMessageBox::information(nullptr, QObject::tr("Backup restored"), detail);
        return;
    case RestoreSwap::Outcome::Failed:
        qCritical() << "Restore failed at startup:" << detail;
        QMessageBox::warning(nullptr, QObject::tr("The backup was not restored"), detail);
        return;
    }
}

// database-backup-spec §4: after migrations, so the backup carries the
// current schema, and after the installation is resolved, so it is filed
// under this node's name.
//
// Returns the line for the status bar, with the reason and the link
// documents-discoverability-spec.md §7 asks for — an empty one when there is
// nothing worth saying. It never stops startup: every outcome, success or
// failure, ends in a sentence and a log entry.
BackupStatusLine::Line runAutomaticBackup(Database&                   database,
                                          const InstallationContext& installation)
{
    if (!BackupSettings::automaticEnabled()) {
        qInfo() << "Automatic daily backup is switched off.";
        return {};
    }

    const QString folder = BackupSettings::automaticFolder();

    QString saved;
    QString error;
    const AutomaticBackup::Outcome outcome =
        AutomaticBackup::runIfDue(database.connection(), folder, installation.nodeId(),
                                  QDate::currentDate(), &saved, &error);

    if (outcome == AutomaticBackup::Outcome::Saved) {
        qInfo() << "Automatic backup written:" << saved;
    } else if (outcome == AutomaticBackup::Outcome::AlreadyDoneToday) {
        qInfo() << "Automatic backup: today's is already in the folder.";
    } else {
        qWarning() << "Automatic backup did not run:" << error;
    }

    // What the line says is BackupStatusLine's, so that the sentence a person
    // reads every morning has a test of its own (§8).
    return BackupStatusLine::forOutcome(outcome, folder, saved, error);
}

} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    // Qt uses these two names to decide where per-user files belong, which is
    // how the database and log folders get located below.
    QCoreApplication::setOrganizationName("Ship Management");
    QCoreApplication::setApplicationName("Ship Management System");

    // Before logging and before anything opens the database: `--data-dir`
    // decides where both of those go (`CLAUDE.md` §10.1).
    QString       optionError;
    const QString throwawayFolder =
        DataDirectoryOption::applyFrom(QCoreApplication::arguments(), &optionError);
    if (!optionError.isEmpty()) {
        // Deliberately not a fall back to the real folder: a mistyped option
        // must not open live data.
        QMessageBox::critical(nullptr, QObject::tr("Cannot start"), optionError);
        return 2;
    }

    startLogging();
    qInfo() << "Ship Management System starting.";
    if (!throwawayFolder.isEmpty()) {
        qInfo() << "Running against a throwaway data folder:" << throwawayFolder;
    }

    // Before anything opens the database: a restore asked for in the last
    // session is finished here, while no connection is holding either file
    // (database-backup-spec §5.3 step 3).
    applyPendingRestore();

    Database database;
    if (!prepareDatabase(database)) {
        Logger::shutdown();
        return 1;
    }

    InstallationContext installation;
    switch (resolveInstallation(database, &installation)) {
    case StartupOutcome::Failed:
        Logger::shutdown();
        return 1;
    case StartupOutcome::Cancelled:
        // Not an error: the user declined to set the application up, and
        // without a recorded mode nothing else may run.
        qInfo() << "Setup cancelled — exiting without configuring.";
        Logger::shutdown();
        return 0;
    case StartupOutcome::Ready:
        break;
    }

    // Declared before the window so they outlive every screen holding a
    // reference to them. The registry owns each module, and each module owns
    // its own repositories.
    VesselRepository     vessels(database.connection(), installation);
    AppSettingRepository appSettings(database.connection());

    // document-control-register-spec.md §4: the vessel types, seeded **into an
    // empty list only** — once, at the office, and never again, so that an
    // office which renamed or retired a type does not find the defaults back
    // the next morning. Here rather than inside Documents, because the vessel
    // form uses the list too and must not depend on anybody having opened
    // that module. Nothing happens on a vessel installation, which has no
    // business inventing the office's list.
    {
        LookupItemRepository lookups(database.connection(), installation);
        if (!lookups.ensureSeeded(LookupList::vesselType(), LookupListDefaults::vesselTypes())) {
            // Not fatal: every screen reads the list and an empty one simply
            // offers no choice, which is better than refusing to start.
            qWarning() << "Could not write the vessel types:" << lookups.errorString();
        }
    }
    ModuleRegistry       modules(database.connection(), installation);

    MainWindow window(installation, vessels, appSettings, modules, database.connection(),
                      dataFolder());
    if (!throwawayFolder.isEmpty()) {
        // So that no screenshot of a manual check can be mistaken for the real
        // installation, and nothing typed here is thought to have been kept.
        window.setWindowTitle(window.windowTitle()
                              + DataDirectoryOption::windowTitleMarker(throwawayFolder));
    }

    window.show();

    // After migrations and after the installation is resolved, so the copy
    // carries the current schema and is filed under this node's name
    // (database-backup-spec §4). Never allowed to stop the program starting,
    // which is why it runs here, with the window already up, and reports
    // through the status bar rather than a dialog.
    const BackupStatusLine::Line notice = runAutomaticBackup(database, installation);
    window.showStartupNotice(notice.text, notice.linkText);

    const int result = app.exec();

    qInfo() << "Ship Management System closing.";
    Logger::shutdown();
    return result;
}
