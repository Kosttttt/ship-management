#include "app/DataDirectoryOption.h"

#include "app/SettingsPage.h"
#include "core/BackupSettings.h"
#include "core/Database.h"
#include "modules/certificates/ui/AttachmentChooser.h"
#include "modules/certificates/ui/TableHeaderSettings.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QDir>
#include <QFile>
#include <QUuid>

namespace {

const QString kOption = QStringLiteral("--data-dir");

// The folder named on the command line, before it is checked. Empty when the
// option is absent; a lone "--data-dir" with nothing after it is an error
// rather than an empty folder, which would mean "the real one".
QString namedFolder(const QStringList& arguments, bool* malformed)
{
    *malformed = false;

    for (int i = 0; i < arguments.size(); ++i) {
        const QString argument = arguments.at(i);

        if (argument.startsWith(kOption + QLatin1Char('='))) {
            const QString folder = argument.mid(kOption.size() + 1);
            *malformed           = folder.isEmpty();
            return folder;
        }

        if (argument == kOption) {
            if (i + 1 >= arguments.size()) {
                *malformed = true;
                return QString();
            }
            return arguments.at(i + 1);
        }
    }

    return QString();
}

} // namespace

QString DataDirectoryOption::applyFrom(const QStringList& arguments, QString* error)
{
    if (error != nullptr) {
        error->clear();
    }

    bool          malformed = false;
    const QString named     = namedFolder(arguments, &malformed);

    if (malformed) {
        if (error != nullptr) {
            *error = QStringLiteral("%1 needs a folder after it, for example:\n"
                                    "  ShipManagement %1 C:/temp/throwaway")
                         .arg(kOption);
        }
        return QString();
    }

    if (named.isEmpty()) {
        return QString();
    }

    // Absolute from here on: every holder below stores the path, and a
    // relative one would mean a different folder the moment anything changed
    // the working directory.
    const QDir    folder(named);
    const QString path = folder.absolutePath();

    if (!folder.exists() && !QDir().mkpath(path)) {
        if (error != nullptr) {
            *error = QStringLiteral("The data folder could not be created:\n%1")
                         .arg(QDir::toNativeSeparators(path));
        }
        return QString();
    }

    if (!folderIsWritable(path)) {
        if (error != nullptr) {
            *error = QStringLiteral("The data folder cannot be written to:\n%1")
                         .arg(QDir::toNativeSeparators(path));
        }
        return QString();
    }

    Database::setFolderOverride(path);

    // One settings file for the whole run, beside the database, so that
    // deleting the folder afterwards leaves nothing behind anywhere else.
    const QString settingsFile = folder.filePath(QStringLiteral("settings.ini"));
    SettingsPage::setSettingsFileOverride(settingsFile);
    BackupSettings::setSettingsFileOverride(settingsFile);
    AttachmentChooser::setSettingsFileOverride(settingsFile);
    TableHeaderSettings::setSettingsFileOverride(settingsFile);
    DocumentWidgetState::setSettingsFileOverride(settingsFile);

    return path;
}

QString DataDirectoryOption::windowTitleMarker(const QString& folder)
{
    return QStringLiteral(" — THROWAWAY DATA: %1").arg(QDir::toNativeSeparators(folder));
}

bool DataDirectoryOption::folderIsWritable(const QString& folder)
{
    const QDir directory(folder);
    if (!directory.exists()) {
        return false;
    }

    // Asking the file system rather than reading permission bits: on Windows
    // the bits say little, and the only question that matters is whether this
    // run can actually put a file there.
    const QString probe =
        directory.filePath(QStringLiteral(".write-test-%1")
                               .arg(QUuid::createUuid().toString(QUuid::Id128)));

    QFile file(probe);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.close();
    return QFile::remove(probe);
}
