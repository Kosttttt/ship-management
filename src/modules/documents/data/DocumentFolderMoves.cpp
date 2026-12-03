#include "modules/documents/data/DocumentFolderMoves.h"

#include "modules/documents/data/DocumentFolderRepository.h"
#include "modules/documents/data/DocumentSql.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

#include <optional>

DocumentFolderMoves::DocumentFolderMoves(QSqlDatabase&             database,
                                         DocumentFolderRepository& folders)
    : m_database(database)
    , m_folders(folders)
{
}

bool DocumentFolderMoves::isOwnDescendant(const QString& folderId,
                                          const QString& candidateParentId, bool* isDescendant)
{
    *isDescendant = false;

    if (candidateParentId.isEmpty()) {
        return true; // the top level is nobody's descendant
    }
    if (candidateParentId == folderId) {
        *isDescendant = true;
        return true;
    }

    // Walk up from the candidate: if the folder being moved is anywhere above
    // it, the move would detach the branch. Upwards rather than downwards
    // because a folder has one parent and any number of children, so this
    // visits a handful of rows instead of the whole library.
    //
    // The step limit guards against a cycle that a half-applied write or a
    // future sync could leave behind. A loop here would hang the program, and
    // "the move is refused" is a far better failure than that.
    QString current = candidateParentId;
    for (int step = 0; step < 100 && !current.isEmpty(); ++step) {
        std::optional<DocumentFolder> folder;
        if (!m_folders.findById(current, &folder)) {
            m_errorString = m_folders.errorString();
            return false;
        }
        if (!folder.has_value()) {
            return true;
        }
        if (folder->parentId == folderId) {
            *isDescendant = true;
            return true;
        }
        current = folder->parentId;
    }
    return true;
}

bool DocumentFolderMoves::moveTo(const QString& folderId, const QString& newParentId)
{
    m_errorString.clear();

    DocumentFolder existing;
    if (!m_folders.findEditable(folderId, &existing)) {
        m_errorString = m_folders.errorString();
        return false;
    }

    if (!newParentId.isEmpty()) {
        std::optional<DocumentFolder> parent;
        if (!m_folders.findById(newParentId, &parent)) {
            m_errorString = m_folders.errorString();
            return false;
        }
        if (!parent.has_value()) {
            m_errorString = QStringLiteral("That folder is no longer there.");
            return false;
        }
        if (parent->vesselId != existing.vesselId) {
            m_errorString = QStringLiteral("A folder cannot be moved to another library.");
            return false;
        }
    }

    bool isDescendant = false;
    if (!isOwnDescendant(folderId, newParentId, &isDescendant)) {
        return false;
    }
    if (isDescendant) {
        m_errorString = QStringLiteral(
            "A folder cannot be moved into itself or into one of its own sub-folders.");
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE document_folder SET"
                                 "  parent_id = ?, position = ?, updated_at = ?,"
                                 "  updated_by = ?, revision = revision + 1"
                                 " WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(DocumentSql::nullableText(newParentId));
    // At the end of its new siblings: a position kept from the old parent
    // would put it in an arbitrary place among them.
    query.addBindValue(m_folders.nextPosition(existing.vesselId, newParentId));
    query.addBindValue(DocumentSql::nowUtc());
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(folderId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not move the folder:\n%1").arg(query.lastError().text());
        return false;
    }
    return query.numRowsAffected() > 0;
}

bool DocumentFolderMoves::trailFor(const QString& folderId, QStringList* names)
{
    m_errorString.clear();
    names->clear();

    QString current = folderId;
    for (int step = 0; step < 100 && !current.isEmpty(); ++step) {
        std::optional<DocumentFolder> folder;
        if (!m_folders.findById(current, &folder)) {
            m_errorString = m_folders.errorString();
            return false;
        }
        if (!folder.has_value()) {
            break;
        }
        names->prepend(folder->name); // built upwards, read downwards
        current = folder->parentId;
    }
    return true;
}

QString DocumentFolderMoves::errorString() const
{
    return m_errorString;
}
