#include "modules/documents/ui/DocumentAttachmentActions.h"

#include "modules/documents/domain/DocumentWords.h"

#include "modules/documents/data/DocumentAttachmentRemovals.h"
#include "modules/documents/data/DocumentAttachmentRepository.h"
#include "modules/documents/data/DocumentAttachmentVersions.h"
#include "modules/documents/service/DocumentAttachmentFiles.h"
#include "modules/documents/ui/DocumentVersionsDialog.h"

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
    return QCoreApplication::translate("DocumentAttachmentActions", text);
}

// §1.3 of documents-layout-spec.md: nothing in this module fails silently.
// A file that has gone between the list being drawn and a button being
// pressed is rare, and a button that does nothing is exactly the complaint
// this round started from.
void sayItIsGone(QWidget* parent)
{
    QMessageBox::information(parent, translated("That file is no longer there"),
                             translated("The list has been re-read; please try again."));
}

} // namespace

DocumentAttachmentActions::DocumentAttachmentActions(DocumentAttachmentRepository& attachments,
                                                     DocumentAttachmentVersions&   versions,
                                                     DocumentAttachmentRemovals&   removals,
                                                     DocumentAttachmentFiles&      files,
                                                     QWidget* dialogParent)
    : m_attachments(attachments)
    , m_versions(versions)
    , m_removals(removals)
    , m_files(files)
    , m_parent(dialogParent)
{
}

bool DocumentAttachmentActions::readFile(const QString& path, QByteArray* data)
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

bool DocumentAttachmentActions::add(const QString& pageId)
{
    if (pageId.isEmpty()) {
        return false;
    }

    const QString path =
        QFileDialog::getOpenFileName(m_parent, translated("Attach a file"), QString(),
                                     translated("All files (*)"));
    if (path.isEmpty()) {
        return false;
    }

    QByteArray data;
    if (!readFile(path, &data)) {
        return false;
    }

    bool          accepted = false;
    const QString description =
        QInputDialog::getText(m_parent, translated("Attach a file"),
                              translated("Description of '%1' (optional):")
                                  .arg(QFileInfo(path).fileName()),
                              QLineEdit::Normal, QString(), &accepted);
    if (!accepted) {
        return false;
    }

    const QString mimeType = QMimeDatabase().mimeTypeForFile(path).name();
    if (!m_attachments.add(pageId, path, description, data, mimeType, nullptr)) {
        // Including the size refusal, which is the repository's to give
        // because it must be given even if a screen forgets to ask (§1.3).
        QMessageBox::warning(m_parent, translated("Could not attach the file"),
                             m_attachments.errorString());
        return false;
    }
    return true;
}

bool DocumentAttachmentActions::uploadVersion(const QString& attachmentId)
{
    if (attachmentId.isEmpty()) {
        return false;
    }

    std::optional<DocumentAttachment> attachment;
    if (!m_attachments.findById(attachmentId, &attachment) || !attachment.has_value()) {
        sayItIsGone(m_parent);
        return false;
    }

    const QString path = QFileDialog::getOpenFileName(
        m_parent, translated("New version of %1").arg(attachment->name), QString(),
        translated("All files (*)"));
    if (path.isEmpty()) {
        return false;
    }

    QByteArray data;
    if (!readFile(path, &data)) {
        return false;
    }

    bool          accepted = false;
    const QString note =
        QInputDialog::getText(m_parent, translated("New version"),
                              translated("What changed in this version (optional):"),
                              QLineEdit::Normal, QString(), &accepted);
    if (!accepted) {
        return false;
    }

    const QString mimeType = QMimeDatabase().mimeTypeForFile(path).name();
    if (!m_attachments.addVersion(attachmentId, path, data, mimeType, note, nullptr)) {
        QMessageBox::warning(m_parent, translated("Could not store the new version"),
                             m_attachments.errorString());
        return false;
    }

    // §1.2: the page now has an unpublished change, and the editor should
    // know that reading it still shows the old version.
    QMessageBox::information(
        m_parent, translated("New version stored"),
        translated("'%1' is now v%2 in the draft. The %3 shows the published version "
                   "until you publish it.")
            .arg(attachment->name)
            .arg(attachment->latest.sequence + 1)
            .arg(DocumentWords::child(m_kind)));
    return true;
}

void DocumentAttachmentActions::openVersion(const QString& versionId)
{
    if (versionId.isEmpty()) {
        return;
    }

    std::optional<DocumentAttachmentVersion> version;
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

    // §1.4: there is no file to open in place, so this opens a copy — and
    // says so, because a change made to that copy is otherwise lost without
    // a word.
    if (!m_files.openCopy(versionId, version->originalFileName, data, nullptr)) {
        QMessageBox::warning(m_parent, translated("Could not open the file"),
                             m_files.errorString());
        return;
    }
    QMessageBox::information(m_parent, translated("Opened a copy"),
                             DocumentAttachmentFiles::openedCopyNotice());
}

void DocumentAttachmentActions::saveVersionAs(const QString& versionId)
{
    if (versionId.isEmpty()) {
        return;
    }

    std::optional<DocumentAttachmentVersion> version;
    if (!m_versions.find(versionId, &version) || !version.has_value()) {
        sayItIsGone(m_parent);
        return;
    }

    const QString target = QFileDialog::getSaveFileName(
        m_parent, translated("Save the file as"), version->originalFileName,
        translated("All files (*)"));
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

void DocumentAttachmentActions::open(const QString& attachmentId)
{
    std::optional<DocumentAttachment> attachment;
    if (!m_attachments.findById(attachmentId, &attachment) || !attachment.has_value()) {
        sayItIsGone(m_parent);
        return;
    }
    // The newest version, which is what the list is showing.
    openVersion(attachment->latest.id);
}

void DocumentAttachmentActions::saveAs(const QString& attachmentId)
{
    std::optional<DocumentAttachment> attachment;
    if (!m_attachments.findById(attachmentId, &attachment) || !attachment.has_value()) {
        sayItIsGone(m_parent);
        return;
    }
    saveVersionAs(attachment->latest.id);
}

bool DocumentAttachmentActions::removeOrUndo(const QString& attachmentId)
{
    std::optional<DocumentAttachment> attachment;
    if (!m_attachments.findById(attachmentId, &attachment) || !attachment.has_value()) {
        sayItIsGone(m_parent);
        return false;
    }

    // Already marked: this is the undo, and it needs no confirmation —
    // nothing is lost by keeping a file.
    if (attachment->removePending) {
        if (!m_removals.setRemovePending(attachmentId, false)) {
            QMessageBox::warning(m_parent, translated("Could not undo the removal"),
                                 m_removals.errorString());
            return false;
        }
        return true;
    }

    const bool published = attachment->published.isValid();

    QMessageBox confirm(m_parent);
    confirm.setIcon(QMessageBox::Question);
    confirm.setWindowTitle(translated("Remove the file?"));
    confirm.setText(translated("Remove '%1' from this %2?")
                            .arg(attachment->name, DocumentWords::child(m_kind)));
    confirm.setInformativeText(
        published
            // §1.2: a published form leaves with the next revision, and can
            // be put back until then.
            ? translated("It stays on the %1, struck through, until the %1's next "
                         "revision is published. You can undo this until then.")
                  .arg(DocumentWords::child(m_kind))
            // Never published, so there is no revision for its removal to be
            // recorded in.
            : translated("It has never been published, so it goes now. Nothing is "
                         "destroyed — a removed file stays in the database."));
    confirm.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    confirm.setDefaultButton(QMessageBox::No);
    if (confirm.exec() != QMessageBox::Yes) {
        return false;
    }

    if (!m_removals.setRemovePending(attachmentId, true)) {
        QMessageBox::warning(m_parent, translated("Could not remove the file"),
                             m_removals.errorString());
        return false;
    }
    return true;
}

void DocumentAttachmentActions::showVersions(const QString& attachmentId)
{
    std::optional<DocumentAttachment> attachment;
    if (!m_attachments.findById(attachmentId, &attachment) || !attachment.has_value()) {
        sayItIsGone(m_parent);
        return;
    }

    auto* dialog = new DocumentVersionsDialog(m_versions, *this, m_parent);
    if (!dialog->showFor(*attachment)) {
        QMessageBox::warning(m_parent, translated("Could not read the versions"),
                             dialog->errorString());
        dialog->deleteLater();
        return;
    }
    dialog->exec();
    dialog->deleteLater();
}
