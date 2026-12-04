#include "core/PreMigrationBackup.h"

#include "core/DatabaseBackup.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSqlDatabase>

#include <algorithm>

namespace {

// §7's name, read back as well as written: the number, then the timestamp.
// Written yyyy-MM-dd_HHmmss on purpose — it sorts as text in the same order
// it sorts in time, which is what lets prune() find the oldest without
// parsing a date.
const QRegularExpression& namePattern()
{
    static const QRegularExpression pattern(
        QStringLiteral(R"(^ship-management\.before-migration-(\d+)-)"
                       R"((\d{4}-\d{2}-\d{2}_\d{6})\.db$)"));
    return pattern;
}

QString timestampOf(const QString& fileName)
{
    const QRegularExpressionMatch match = namePattern().match(fileName);
    return match.hasMatch() ? match.captured(2) : QString();
}

// Ours only, newest first.
QStringList oursIn(const QString& folder)
{
    QDir directory(folder);
    if (!directory.exists()) {
        return {};
    }

    QStringList ours;
    const QFileInfoList entries =
        directory.entryInfoList({QStringLiteral("*.db")}, QDir::Files, QDir::Name);
    for (const QFileInfo& entry : entries) {
        if (PreMigrationBackup::isPreMigrationFileName(entry.fileName())) {
            ours.append(entry.fileName());
        }
    }

    std::sort(ours.begin(), ours.end(), [](const QString& a, const QString& b) {
        return timestampOf(a) > timestampOf(b);
    });
    return ours;
}

} // namespace

QString PreMigrationBackup::fileNameFor(int migrationVersion, const QDateTime& when)
{
    // The number padded to three digits, like the migration files themselves
    // (001_… , 016_…), so the backups of one database sort the way its
    // migrations do.
    return QStringLiteral("ship-management.before-migration-%1-%2.db")
        .arg(migrationVersion, 3, 10, QLatin1Char('0'))
        .arg(when.toString(QStringLiteral("yyyy-MM-dd_HHmmss")));
}

bool PreMigrationBackup::isPreMigrationFileName(const QString& fileName)
{
    return namePattern().match(fileName).hasMatch();
}

int PreMigrationBackup::prune(const QString& folder, int keep, QStringList* removed)
{
    if (removed != nullptr) {
        removed->clear();
    }
    if (keep < 0) {
        return 0;
    }

    const QStringList ours    = oursIn(folder);
    int               deleted = 0;

    // Newest first, so everything from index `keep` on is older than what is
    // being kept. Only names this file recognises as its own ever get here,
    // which is the whole reason prune is a function rather than three lines
    // inside write() (§7: "never touch other files").
    for (int index = keep; index < ours.size(); ++index) {
        const QString path = QDir(folder).filePath(ours.at(index));
        if (!QFile::remove(path)) {
            // A file that will not delete — open in a sync client, say — is
            // not worth failing a migration over. The next one tries again.
            continue;
        }
        ++deleted;
        if (removed != nullptr) {
            removed->append(ours.at(index));
        }
    }
    return deleted;
}

bool PreMigrationBackup::write(QSqlDatabase& connection, const QString& folder,
                               int migrationVersion, const QDateTime& when,
                               QString* savedPath, QString* errorString)
{
    savedPath->clear();
    errorString->clear();

    if (folder.isEmpty()) {
        *errorString = QStringLiteral("No folder was given for the pre-migration backup.");
        return false;
    }

    const QString target = QDir(folder).filePath(fileNameFor(migrationVersion, when));

    // The same checked write the daily backup uses: a temporary file,
    // PRAGMA integrity_check, then the rename. A copy that failed its check
    // is never left looking good (database-backup-spec §2).
    if (!DatabaseBackup::writeTo(connection, target, errorString)) {
        return false;
    }

    *savedPath = target;

    // Pruned after the new one is in place, so a crash between the two leaves
    // six copies rather than four.
    prune(folder, kKeepNewest);
    return true;
}
