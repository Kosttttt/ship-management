#include "core/BackupStatusLine.h"

#include <QCoreApplication>
#include <QDir>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("BackupStatusLine", text);
}

// §7: the reason, short enough for a status bar. AutomaticBackup's own
// sentences are three lines long with advice in them — right for a dialog in
// Settings, too long for one line beside the node id. The folder is what
// makes the short version useful, so it is named.
QString shortReason(const QString& folder, const QString& reason)
{
    if (folder.isEmpty()) {
        return translated("no backup folder has been chosen");
    }
    if (!QDir(folder).exists()) {
        return translated("the backup folder %1 is not available")
            .arg(QDir::toNativeSeparators(folder));
    }
    // Something else went wrong while writing — a full disk, a file locked by
    // a sync client. AutomaticBackup's first line is the useful part.
    const QString firstLine = reason.section(QLatin1Char('\n'), 0, 0).trimmed();
    return firstLine.isEmpty() ? translated("the backup could not be written") : firstLine;
}

} // namespace

BackupStatusLine::Line BackupStatusLine::forOutcome(AutomaticBackup::Outcome outcome,
                                                    const QString&           folder,
                                                    const QString&           savedPath,
                                                    const QString&           reason)
{
    Line line;
    switch (outcome) {
    case AutomaticBackup::Outcome::AlreadyDoneToday:
        // Nothing to say: the backup is there, and a line every morning about
        // something that worked is a line people stop reading.
        return line;
    case AutomaticBackup::Outcome::Saved:
        line.text = translated("Backed up to %1").arg(QDir::toNativeSeparators(savedPath));
        return line;
    case AutomaticBackup::Outcome::NoFolder:
    case AutomaticBackup::Outcome::Failed:
        // The unplugged drive, the cloud folder that is not running. Worth
        // saying out loud, never worth refusing to start over — and now it
        // says which and offers the way to fix it.
        line.text     = translated("Automatic backup did not run — %1.")
                        .arg(shortReason(folder, reason));
        line.linkText = translated("Open Settings");
        return line;
    }
    return line;
}
