#include "modules/documents/service/DocumentAttachmentFiles.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentAttachmentFiles", text);
}

// A file name safe to write, keeping the extension — which is what decides
// the program the computer opens it with. A name out of the database is not
// to be trusted as a path: "..\\..\\something.docx" is a file name as far as
// SQLite is concerned.
QString safeName(const QString& fileName)
{
    const QString base = QFileInfo(fileName).fileName();
    QString       safe;
    for (const QChar character : base) {
        safe.append(character.isLetterOrNumber() || character == QLatin1Char('.')
                            || character == QLatin1Char('-') || character == QLatin1Char('_')
                            || character == QLatin1Char(' ')
                        ? character
                        : QLatin1Char('_'));
    }
    return safe.isEmpty() ? QStringLiteral("attachment") : safe;
}

} // namespace

DocumentAttachmentFiles::DocumentAttachmentFiles(const QString& temporaryRoot)
    : m_root(temporaryRoot)
{
}

QString DocumentAttachmentFiles::openedCopyNotice()
{
    return translated("Opened a copy. To change the file, edit it and use Upload new version.");
}

bool DocumentAttachmentFiles::writeTemporaryCopy(const QString& versionId,
                                                 const QString& fileName,
                                                 const QByteArray& data, QString* writtenPath)
{
    m_errorString.clear();
    if (writtenPath != nullptr) {
        writtenPath->clear();
    }

    if (m_root.isEmpty()) {
        m_errorString = QStringLiteral("There is nowhere to write the copy to.");
        return false;
    }

    QDir directory(m_root);
    if (!directory.mkpath(versionId)) {
        m_errorString =
            QStringLiteral("Could not make a folder for the copy:\n%1").arg(m_root);
        return false;
    }

    const QString path = directory.filePath(versionId + QLatin1Char('/') + safeName(fileName));

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        m_errorString =
            QStringLiteral("Could not write the copy:\n%1").arg(file.errorString());
        return false;
    }
    if (file.write(data) != data.size()) {
        m_errorString =
            QStringLiteral("Could not write the whole file:\n%1").arg(file.errorString());
        file.close();
        file.remove(); // a half-written copy is worse than none
        return false;
    }
    file.close();

    if (writtenPath != nullptr) {
        *writtenPath = path;
    }
    return true;
}

bool DocumentAttachmentFiles::openCopy(const QString& versionId, const QString& fileName,
                                       const QByteArray& data, QString* writtenPath)
{
    QString path;
    if (!writeTemporaryCopy(versionId, fileName, data, &path)) {
        return false;
    }
    if (writtenPath != nullptr) {
        *writtenPath = path;
    }

    // Qt's own way of asking the desktop to open a file, so this works the
    // same on Windows, macOS and Linux (CLAUDE.md §2 — no platform APIs).
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        m_errorString =
            QStringLiteral("This computer has nothing registered to open '%1'.\n\n"
                           "The copy is at:\n%2")
                .arg(QFileInfo(path).fileName(), path);
        return false;
    }
    return true;
}

bool DocumentAttachmentFiles::saveAs(const QString& targetPath, const QByteArray& data)
{
    m_errorString.clear();

    QFile file(targetPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        m_errorString =
            QStringLiteral("Could not save the file:\n%1").arg(file.errorString());
        return false;
    }
    if (file.write(data) != data.size()) {
        m_errorString =
            QStringLiteral("Could not save the whole file:\n%1").arg(file.errorString());
        return false;
    }
    return true;
}

bool DocumentAttachmentFiles::cleanUp(int* removedFiles)
{
    m_errorString.clear();
    if (removedFiles != nullptr) {
        *removedFiles = 0;
    }

    QDir directory(m_root);
    if (m_root.isEmpty() || !directory.exists()) {
        return true; // nothing was ever written, which is not a failure
    }

    int  removed = 0;
    bool allGone = true;

    // Only this folder's contents, and only ever this folder's: the root is
    // the one place this class is allowed to delete from, and it is the one
    // the caller passed in.
    const QFileInfoList entries = directory.entryInfoList(
        QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden);
    for (const QFileInfo& entry : entries) {
        if (entry.isDir()) {
            QDir      sub(entry.absoluteFilePath());
            const int count = static_cast<int>(
                sub.entryInfoList(QDir::Files | QDir::Hidden).size());
            if (sub.removeRecursively()) {
                removed += count;
            } else {
                allGone = false;
            }
            continue;
        }
        if (QFile::remove(entry.absoluteFilePath())) {
            ++removed;
        } else {
            allGone = false;
        }
    }

    if (removedFiles != nullptr) {
        *removedFiles = removed;
    }
    if (!allGone) {
        // Not an error worth stopping anything for: a copy still open in
        // another program cannot be deleted, and the next start will try
        // again.
        m_errorString =
            QStringLiteral("Some copies could not be deleted, probably because they are "
                           "still open. They will be cleared at the next start.");
    }
    return allGone;
}
