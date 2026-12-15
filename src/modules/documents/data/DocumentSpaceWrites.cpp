#include "modules/documents/data/DocumentSpaceWrites.h"

#include "modules/documents/data/DocumentLibraryScope.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/data/DocumentSql.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

DocumentSpaceWrites::DocumentSpaceWrites(QSqlDatabase&            database,
                                         DocumentSpaceRepository& documents)
    : m_database(database)
    , m_documents(documents)
{
}

bool DocumentSpaceWrites::create(const QString& vesselId, const QString& folderId,
                                     const QString& name, SpaceKind kind,
                                     const QString& description, QString* newId,
                                     const QString& documentNumber)
{
    m_errorString.clear();

    if (name.trimmed().isEmpty()) {
        m_errorString = QStringLiteral("A document needs a name.");
        return false;
    }
    if (kindToCode(kind).isEmpty()) {
        m_errorString = QStringLiteral("Choose whether this is a manual, a collection or a file.");
        return false;
    }

    bool editable = false;
    if (!m_documents.scope().mayEdit(vesselId, &editable)) {
        m_errorString = m_documents.scope().errorString();
        return false;
    }
    if (!editable) {
        m_errorString = DocumentLibraryScope::refusalFor(vesselId);
        return false;
    }

    const QString id  = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString now = DocumentSql::nowUtc();

    QSqlQuery insert(m_database);
    insert.prepare(QStringLiteral(
        "INSERT INTO document_space"
        " (id, name, kind, vessel_id, description, position, folder_id,"
        "  document_number, first_revision_number,"
        "  created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        // **first_revision_number 0** — Rev 0 for every document created from
        // this step on (document-control-register-spec.md §6). Written here
        // rather than left to the column's DEFAULT, which is 1 on purpose:
        // the default is what keeps the documents that already existed
        // starting at Rev 1, and renumbering their published history is not
        // something this program may do.
        " VALUES (?, ?, ?, ?, ?, ?, ?, ?, 0, ?, ?, ?, ?, 0, ?, 1)"));
    insert.addBindValue(id);
    insert.addBindValue(name.trimmed());
    insert.addBindValue(kindToCode(kind));
    insert.addBindValue(DocumentSql::nullableText(vesselId));
    insert.addBindValue(DocumentSql::nullableText(description.trimmed()));
    insert.addBindValue(m_documents.nextPosition(vesselId, folderId));
    insert.addBindValue(DocumentSql::nullableText(folderId));
    insert.addBindValue(DocumentSql::nullableText(documentNumber.trimmed()));
    insert.addBindValue(now);
    insert.addBindValue(DocumentSql::systemUser());
    insert.addBindValue(now);
    insert.addBindValue(DocumentSql::systemUser());
    insert.addBindValue(m_documents.nodeId());

    if (!insert.exec()) {
        m_errorString =
            QStringLiteral("Could not create the document:\n%1").arg(insert.lastError().text());
        return false;
    }
    if (newId != nullptr) {
        *newId = id;
    }
    return true;
}

bool DocumentSpaceWrites::rename(const QString& documentId, const QString& name)
{
    m_errorString.clear();

    if (name.trimmed().isEmpty()) {
        m_errorString = QStringLiteral("A document needs a name.");
        return false;
    }

    DocumentSpace existing;
    if (!m_documents.findEditable(documentId, &existing)) {
        m_errorString = m_documents.errorString();
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE document_space SET"
                                 "  name = ?, updated_at = ?, updated_by = ?,"
                                 "  revision = revision + 1"
                                 " WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(name.trimmed());
    query.addBindValue(DocumentSql::nowUtc());
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(documentId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not rename the document:\n%1").arg(query.lastError().text());
        return false;
    }
    return query.numRowsAffected() > 0;
}

bool DocumentSpaceWrites::moveToFolder(const QString& documentId, const QString& folderId)
{
    m_errorString.clear();

    DocumentSpace existing;
    if (!m_documents.findEditable(documentId, &existing)) {
        m_errorString = m_documents.errorString();
        return false;
    }

    // The folder has to be in this document's own library. Checked with a
    // COUNT rather than through DocumentFolderRepository, which would mean
    // the two repositories each holding a reference to the other — the same
    // choice DocumentFolderRemovals makes in the other direction.
    if (!folderId.isEmpty()) {
        QSqlQuery folder(m_database);
        folder.prepare(QStringLiteral("SELECT COUNT(*) FROM document_folder"
                                      " WHERE id = ? AND is_deleted = 0 AND %1")
                           .arg(DocumentSql::libraryCondition()));
        folder.addBindValue(folderId);
        DocumentSql::bindLibraryCondition(folder, existing.vesselId);

        if (!folder.exec() || !folder.next()) {
            m_errorString = QStringLiteral("Could not check the folder:\n%1")
                                .arg(folder.lastError().text());
            return false;
        }
        if (folder.value(0).toInt() == 0) {
            m_errorString = QStringLiteral(
                "That folder is no longer there, or it is in another library.");
            return false;
        }
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE document_space SET"
                                 "  folder_id = ?, position = ?, updated_at = ?,"
                                 "  updated_by = ?, revision = revision + 1"
                                 " WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(DocumentSql::nullableText(folderId));
    // Last in its new folder: a position kept from the old one would put it
    // in an arbitrary place among its new neighbours.
    query.addBindValue(m_documents.nextPosition(existing.vesselId, folderId));
    query.addBindValue(DocumentSql::nowUtc());
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(documentId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not move the document:\n%1").arg(query.lastError().text());
        return false;
    }
    return query.numRowsAffected() > 0;
}

bool DocumentSpaceWrites::softDelete(const QString& documentId)
{
    m_errorString.clear();

    DocumentSpace existing;
    if (!m_documents.findEditable(documentId, &existing)) {
        m_errorString = m_documents.errorString();
        return false;
    }

    // The old rule that a vessel's space could not be deleted is gone with
    // the automatic space it was about (§3.2). A vessel library's documents
    // are ordinary documents now, and §5 offers Delete on any of them.
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE document_space SET"
                                 "  is_deleted = 1, updated_at = ?, updated_by = ?,"
                                 "  revision = revision + 1"
                                 " WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(DocumentSql::nowUtc());
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(documentId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not delete the document:\n%1").arg(query.lastError().text());
        return false;
    }
    return query.numRowsAffected() > 0;
}

QString DocumentSpaceWrites::errorString() const
{
    return m_errorString;
}
