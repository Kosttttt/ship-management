#include "modules/documents/data/DocumentFolderRemovals.h"

#include "modules/documents/data/DocumentFolderRepository.h"
#include "modules/documents/data/DocumentSql.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

DocumentFolderRemovals::DocumentFolderRemovals(QSqlDatabase&             database,
                                               DocumentFolderRepository& folders)
    : m_database(database)
    , m_folders(folders)
{
}

bool DocumentFolderRemovals::isEmpty(const QString& folderId, bool* empty, QString* whyNot)
{
    m_errorString.clear();
    *empty = true;
    if (whyNot != nullptr) {
        whyNot->clear();
    }

    // Two counts: sub-folders, and documents.
    //
    // `document_space` is another repository's table, and this is the one
    // place in the module that reads it from outside its own repository — a
    // COUNT, not a second copy of any of its rules. Going through
    // DocumentSpaceRepository instead would mean the folder repository and
    // the document repository each holding a reference to the other.
    QSqlQuery subFolders(m_database);
    subFolders.prepare(QStringLiteral("SELECT COUNT(*) FROM document_folder"
                                   " WHERE is_deleted = 0 AND parent_id = ?"));
    subFolders.addBindValue(folderId);

    QSqlQuery documents(m_database);
    documents.prepare(QStringLiteral("SELECT COUNT(*) FROM document_space"
                                     " WHERE is_deleted = 0 AND folder_id = ?"));
    documents.addBindValue(folderId);

    if (!subFolders.exec() || !subFolders.next() || !documents.exec() || !documents.next()) {
        m_errorString = QStringLiteral("Could not check whether the folder is empty:\n%1")
                            .arg(subFolders.lastError().text() + documents.lastError().text());
        return false;
    }

    const int folderCount   = subFolders.value(0).toInt();
    const int documentCount = documents.value(0).toInt();
    *empty                  = folderCount == 0 && documentCount == 0;

    if (!*empty && whyNot != nullptr) {
        *whyNot = QStringLiteral("This folder still holds %1. Move or delete them first.")
                      .arg(folderCount > 0 && documentCount > 0
                               ? QStringLiteral("sub-folders and documents")
                               : (folderCount > 0 ? QStringLiteral("sub-folders")
                                                  : QStringLiteral("documents")));
    }
    return true;
}

bool DocumentFolderRemovals::softDelete(const QString& folderId)
{
    m_errorString.clear();

    DocumentFolder existing;
    if (!m_folders.findEditable(folderId, &existing)) {
        m_errorString = m_folders.errorString();
        return false;
    }

    bool    empty = false;
    QString whyNot;
    if (!isEmpty(folderId, &empty, &whyNot)) {
        return false;
    }
    if (!empty) {
        m_errorString = whyNot;
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE document_folder SET"
                                 "  is_deleted = 1, updated_at = ?, updated_by = ?,"
                                 "  revision = revision + 1"
                                 " WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(DocumentSql::nowUtc());
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(folderId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not delete the folder:\n%1").arg(query.lastError().text());
        return false;
    }
    return query.numRowsAffected() > 0;
}

QString DocumentFolderRemovals::errorString() const
{
    return m_errorString;
}
