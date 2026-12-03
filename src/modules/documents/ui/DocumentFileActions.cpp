#include "modules/documents/ui/DocumentFileActions.h"

#include "modules/documents/data/DocumentFileVersions.h"
#include "modules/documents/service/DocumentAttachmentFiles.h"
#include "modules/documents/service/DocumentFilePublisher.h"
#include "modules/documents/ui/DocumentFileHistoryDialog.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeDatabase>

#include <optional>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentFileActions", text);
}

void sayItIsGone(QWidget* parent)
{
    QMessageBox::information(parent, translated("That version is no longer there"),
                             translated("The document has been re-read; please try again."));
}

} // namespace

DocumentFileActions::DocumentFileActions(DocumentFilePublisher&   publisher,
                                         DocumentFileVersions&    versions,
                                         DocumentAttachmentFiles& files, QWidget* dialogParent)
    : m_publisher(publisher)
    , m_versions(versions)
    , m_files(files)
    , m_parent(dialogParent)
{
}

bool DocumentFileActions::readFile(const QString& path, QByteArray* data)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(m_parent, translated("Could not read the file"),
                             translated("%1\n\n%2").arg(path, file.errorString()));
        return false;
    }
    *data = file.readAll();
    return true;
}

bool DocumentFileActions::upload(const QString& documentId)
{
    if (documentId.isEmpty()) {
        return false;
    }

    const QString path =
        QFileDialog::getOpenFileName(m_parent, translated("New version of the document"),
                                     QString(), translated("All files (*)"));
    if (path.isEmpty()) {
        return false;
    }

    QByteArray data;
    if (!readFile(path, &data)) {
        return false;
    }

    // §2: the office's own words for this revision of the file — "Rev 3 —
    // approved DNV 12 May 2024". Optional, because a working copy of a plan
    // has no such wording yet.
    bool          accepted = false;
    const QString label    = QInputDialog::getText(
        m_parent, translated("New version"),
        translated("Revision label for '%1' (optional):").arg(QFileInfo(path).fileName()),
        QLineEdit::Normal, QString(), &accepted);
    if (!accepted) {
        return false;
    }

    const QString note =
        QInputDialog::getText(m_parent, translated("New version"),
                              translated("What changed in this version (optional):"),
                              QLineEdit::Normal, QString(), &accepted);
    if (!accepted) {
        return false;
    }

    const QString mimeType = QMimeDatabase().mimeTypeForFile(path).name();
    if (!m_publisher.upload(documentId, QFileInfo(path).fileName(), data, mimeType, label, note,
                            nullptr)) {
        // Including the 25 MB refusal and the read-only library refusal,
        // which are the service's to give because they must be given even if
        // a screen forgets to ask.
        QMessageBox::warning(m_parent, translated("Could not store the new version"),
                             m_publisher.errorString());
        return false;
    }

    QMessageBox::information(
        m_parent, translated("New version stored"),
        translated("The document now has an unpublished new version. Everybody reading it "
                   "still gets the published one until you publish this."));
    return true;
}

bool DocumentFileActions::publish(const QString& documentId)
{
    if (documentId.isEmpty()) {
        return false;
    }

    bool          accepted = false;
    const QString note =
        QInputDialog::getText(m_parent, translated("Publish the document"),
                              translated("What this revision changes (optional):"),
                              QLineEdit::Normal, QString(), &accepted);
    if (!accepted) {
        return false;
    }

    int published = 0;
    if (!m_publisher.publish(documentId, note, &published)) {
        // Including "there is nothing to publish", which is a refusal and
        // not an error: a revision that changed nothing is a line in the
        // Record of Revisions that means nothing.
        QMessageBox::warning(m_parent, translated("Could not publish the document"),
                             m_publisher.errorString());
        return false;
    }

    QMessageBox::information(m_parent, translated("Published"),
                             translated("This document is now Rev %1.").arg(published));
    return true;
}

void DocumentFileActions::open(const QString& versionId)
{
    if (versionId.isEmpty()) {
        return;
    }

    std::optional<DocumentFileVersion> version;
    if (!m_versions.find(versionId, &version) || !version.has_value()) {
        sayItIsGone(m_parent);
        return;
    }

    QByteArray data;
    if (!m_versions.data(versionId, &data)) {
        QMessageBox::warning(m_parent, translated("Could not read the file"),
                             m_versions.errorString());
        return;
    }

    // There is no file to open in place — the bytes are in the database — so
    // this opens a copy and says so, exactly as an attachment does.
    if (!m_files.openCopy(versionId, version->originalFileName, data, nullptr)) {
        QMessageBox::warning(m_parent, translated("Could not open the file"),
                             m_files.errorString());
        return;
    }
    QMessageBox::information(m_parent, translated("Opened a copy"),
                             DocumentAttachmentFiles::openedCopyNotice());
}

void DocumentFileActions::saveAs(const QString& versionId)
{
    if (versionId.isEmpty()) {
        return;
    }

    std::optional<DocumentFileVersion> version;
    if (!m_versions.find(versionId, &version) || !version.has_value()) {
        sayItIsGone(m_parent);
        return;
    }

    const QString target =
        QFileDialog::getSaveFileName(m_parent, translated("Save the document as"),
                                     version->originalFileName, translated("All files (*)"));
    if (target.isEmpty()) {
        return;
    }

    QByteArray data;
    if (!m_versions.data(versionId, &data)) {
        QMessageBox::warning(m_parent, translated("Could not read the file"),
                             m_versions.errorString());
        return;
    }
    if (!m_files.saveAs(target, data)) {
        QMessageBox::warning(m_parent, translated("Could not save the file"),
                             m_files.errorString());
    }
}

void DocumentFileActions::showHistory(const QString& documentId, const QString& documentName)
{
    if (documentId.isEmpty()) {
        return;
    }

    DocumentFileHistoryDialog dialog(m_publisher, *this, m_parent);
    if (!dialog.showFor(documentId, documentName)) {
        QMessageBox::warning(m_parent, translated("Could not read the versions"),
                             dialog.errorString());
        return;
    }
    dialog.exec();
}
