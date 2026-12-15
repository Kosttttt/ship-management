#include "modules/documents/ui/DocumentLibraryActions.h"

#include "modules/documents/data/DocumentFolderMoves.h"
#include "modules/documents/data/DocumentFolderRemovals.h"
#include "modules/documents/data/DocumentFolderRepository.h"
#include "modules/documents/data/DocumentPageRemovals.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/data/DocumentSpaceWrites.h"
#include "modules/documents/data/DocumentStandardFolderApplier.h"
#include "modules/documents/data/DocumentStandardFolders.h"
#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/ui/DocumentNewDialog.h"
#include "modules/documents/service/DocumentCreation.h"
#include "modules/documents/ui/DocumentMoveTargetDialog.h"
#include "modules/documents/ui/DocumentStandardFoldersDialog.h"

#include <QInputDialog>
#include <QMessageBox>
#include <QWidget>

#include <optional>

DocumentLibraryActions::DocumentLibraryActions(
    DocumentFolderRepository& folders, DocumentFolderMoves& folderMoves,
    DocumentFolderRemovals& folderRemovals, DocumentSpaceRepository& documents,
    DocumentSpaceWrites& documentWrites, DocumentPageRepository& pages,
    DocumentPageRemovals& pageRemovals, DocumentStandardFolderApplier& standardFolders,
    DocumentStandardFolders& standardStructure, DocumentCreation& creation, QWidget* parent)
    : m_folders(folders)
    , m_folderMoves(folderMoves)
    , m_folderRemovals(folderRemovals)
    , m_documents(documents)
    , m_documentWrites(documentWrites)
    , m_pages(pages)
    , m_pageRemovals(pageRemovals)
    , m_standardFolders(standardFolders)
    , m_standardStructure(standardStructure)
    , m_creation(creation)
    , m_parent(parent)
{
}

bool DocumentLibraryActions::createFolder(const QString& vesselId, const QString& parentFolderId)
{
    bool    accepted = false;
    const QString name = QInputDialog::getText(
        m_parent, QObject::tr("New folder"), QObject::tr("Folder name:"), QLineEdit::Normal,
        QString(), &accepted);
    if (!accepted || name.trimmed().isEmpty()) {
        return false;
    }

    if (!m_folders.create(vesselId, parentFolderId, name)) {
        QMessageBox::warning(m_parent, QObject::tr("Could not create the folder"),
                             m_folders.errorString());
        return false;
    }
    return true;
}

bool DocumentLibraryActions::createDocument(const QString& vesselId, const QString& folderId,
                                            SpaceKind preselected, QString* newDocumentId,
                                            QString* newPageId, const QString& where)
{
    // §4: one dialog with the three kinds explained in it. It used to be a
    // bare "Name:" box, opened from three menu items that said nothing
    // about what the difference between them was — and the difference
    // decides how the document is revision-controlled for the rest of its
    // life.
    DocumentNewDialog dialog(where, preselected, m_parent);
    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }
    const SpaceKind kind = dialog.kind();
    const QString   name = dialog.title();
    if (kind == SpaceKind::Unset || name.isEmpty()) {
        // Create is disabled until both are given, so this is belt and
        // braces rather than a path anybody can take.
        return false;
    }

    // §5: the document **and its first section**, in one transaction. The
    // rule about which section that is belongs to the service layer; this
    // asks and reports, as everything else here does.
    if (!m_creation.create(vesselId, folderId, name, kind, QString(), newDocumentId,
                           newPageId, dialog.documentNumber())) {
        QMessageBox::warning(m_parent, QObject::tr("Could not create the document"),
                             m_creation.errorString());
        return false;
    }
    return true;
}

bool DocumentLibraryActions::rename(const DocumentLibraryNode& node, const QString& currentName)
{
    if (!node.isFolder() && !node.isDocument()) {
        return false;
    }

    bool          accepted = false;
    const QString name     = QInputDialog::getText(
        m_parent, node.isFolder() ? QObject::tr("Rename folder") : QObject::tr("Rename document"),
        QObject::tr("Name:"), QLineEdit::Normal, currentName, &accepted);
    if (!accepted || name.trimmed() == currentName) {
        return false;
    }

    const bool ok = node.isFolder() ? m_folders.rename(node.id, name)
                                    : m_documentWrites.rename(node.id, name);
    if (!ok) {
        QMessageBox::warning(m_parent, QObject::tr("Could not rename it"),
                             node.isFolder() ? m_folders.errorString()
                                             : m_documentWrites.errorString());
        return false;
    }
    return true;
}

bool DocumentLibraryActions::moveTo(const DocumentLibraryNode&   node,
                                    const QList<DocumentFolder>& folders)
{
    if (!node.isFolder() && !node.isDocument()) {
        return false;
    }

    // A folder is not offered itself or anything beneath it; a document has
    // no descendants among the folders, so nothing is excluded for one.
    const DocumentMoveTargetDialog::Choice choice = DocumentMoveTargetDialog::ask(
        m_parent,
        node.isFolder() ? QObject::tr("Move folder") : QObject::tr("Move document"), folders,
        node.isFolder() ? node.id : QString());
    if (!choice.accepted) {
        return false;
    }

    const bool ok = node.isFolder() ? m_folderMoves.moveTo(node.id, choice.folderId)
                                    : m_documentWrites.moveToFolder(node.id, choice.folderId);
    if (!ok) {
        QMessageBox::warning(m_parent, QObject::tr("Could not move it"),
                             node.isFolder() ? m_folderMoves.errorString()
                                             : m_documentWrites.errorString());
        return false;
    }
    return true;
}

bool DocumentLibraryActions::remove(const DocumentLibraryNode& node, const QString& name)
{
    if (node.isFolder()) {
        // §5: empty folders only, **and say why otherwise**. The repository
        // decides and supplies the sentence; this only shows it, so the
        // screen and the database cannot disagree about what is in the way.
        bool    empty = false;
        QString whyNot;
        if (!m_folderRemovals.isEmpty(node.id, &empty, &whyNot)) {
            QMessageBox::warning(m_parent, QObject::tr("Could not delete the folder"),
                                 m_folderRemovals.errorString());
            return false;
        }
        if (!empty) {
            QMessageBox::information(m_parent, QObject::tr("The folder is not empty"), whyNot);
            return false;
        }

        if (QMessageBox::question(m_parent, QObject::tr("Delete folder?"),
                                  QObject::tr("Delete '%1'?").arg(name))
            != QMessageBox::Yes) {
            return false;
        }
        if (!m_folderRemovals.softDelete(node.id)) {
            QMessageBox::warning(m_parent, QObject::tr("Could not delete the folder"),
                                 m_folderRemovals.errorString());
            return false;
        }
        return true;
    }

    if (!node.isDocument()) {
        return false;
    }

    std::optional<DocumentSpace> document;
    if (!m_documents.findById(node.id, &document) || !document.has_value()) {
        return false;
    }

    // How many pages go with it. A document with pages reads much smaller
    // than it is, which is what the old space deletion said too.
    QList<DocumentPage> pages;
    if (document->hasPages() && !m_pages.listTree(node.id, &pages)) {
        QMessageBox::warning(
            m_parent,
            QObject::tr("Could not read the %1").arg(DocumentWords::childPlural(document->kind)),
            m_pages.errorString());
        return false;
    }

    QMessageBox confirmation(m_parent);
    confirmation.setIcon(QMessageBox::Question);
    confirmation.setWindowTitle(QObject::tr("Delete document?"));
    confirmation.setText(QObject::tr("Delete '%1'?").arg(name));

    // Spelled out rather than with %n: without a translation file Qt's plural
    // form renders literally as "page(s)", which is how the last round found
    // "2 certificate(s)" on screen.
    QString detail;
    if (document->isFile()) {
        detail = QObject::tr("Every version of the file goes with it.");
    } else if (pages.isEmpty()) {
        detail = QObject::tr("It has no %1.").arg(DocumentWords::childPlural(document->kind));
    } else if (pages.size() == 1) {
        detail =
            QObject::tr("Its one %1 goes with it.").arg(DocumentWords::child(document->kind));
    } else {
        detail = QObject::tr("Its %1 go with it.")
                     .arg(DocumentWords::childCount(document->kind, pages.size()));
    }
    confirmation.setInformativeText(
        detail
        + QObject::tr(" Nothing is destroyed — a deleted document stays in the database and "
                      "can be brought back by hand."));
    confirmation.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    confirmation.setDefaultButton(QMessageBox::No);

    if (confirmation.exec() != QMessageBox::Yes) {
        return false;
    }

    // The pages first: a document that vanished with its pages still live
    // would leave them unreachable rather than deleted.
    if (document->hasPages() && !m_pageRemovals.softDeleteSpacePages(node.id)) {
        QMessageBox::warning(m_parent, QObject::tr("Could not delete the document"),
                             m_pageRemovals.errorString());
        return false;
    }
    if (!m_documentWrites.softDelete(node.id)) {
        QMessageBox::warning(m_parent, QObject::tr("Could not delete the document"),
                             m_documentWrites.errorString());
        return false;
    }
    return true;
}

bool DocumentLibraryActions::applyStandardFolders(const QString& vesselId)
{
    int added = 0;
    if (!m_standardFolders.applyTo(vesselId, &added)) {
        QMessageBox::warning(m_parent, QObject::tr("Could not apply the standard folders"),
                             m_standardFolders.errorString());
        return false;
    }

    // Including "none", because a menu item that looks as though it did
    // nothing is one people press again — and §2's whole point is that
    // pressing it twice is harmless.
    QMessageBox::information(
        m_parent, QObject::tr("Standard folders"),
        added == 0 ? QObject::tr("This library already has every standard folder.")
                   : (added == 1 ? QObject::tr("One folder was added.")
                                 : QObject::tr("%1 folders were added.").arg(added)));
    return added > 0;
}

bool DocumentLibraryActions::editStandardStructure()
{
    // The dialog does the editing; this only opens it and reports whether
    // anything came of it. It writes to the standard structure and to no
    // library, which is why nothing is applied here (§2).
    DocumentStandardFoldersDialog dialog(m_standardStructure, m_parent);
    dialog.exec();
    return dialog.wasChanged();
}
