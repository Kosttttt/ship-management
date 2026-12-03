#include "modules/documents/data/DocumentFolderRepository.h"

#include "modules/documents/data/DocumentLibraryScope.h"
#include "modules/documents/data/DocumentSql.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {

// Positional, and read back positionally in folderFromRow(). Anything new
// goes on the END of this list, never into the middle: inserting a column
// anywhere else shifts every field after it by one, and nothing about that
// mistake looks wrong at a glance.
const QString kColumns =
    QStringLiteral("id, vessel_id, parent_id, name, position, standard_folder_id");

DocumentFolder folderFromRow(const QSqlQuery& query)
{
    DocumentFolder folder;
    folder.id = query.value(0).toString();
    // NULL reads back as an empty QString, which is what "the Company
    // library" and "the top level" mean here.
    folder.vesselId         = query.value(1).toString();
    folder.parentId         = query.value(2).toString();
    folder.name             = query.value(3).toString();
    folder.position         = query.value(4).toInt();
    folder.standardFolderId = query.value(5).toString();
    return folder;
}

} // namespace

DocumentFolderRepository::DocumentFolderRepository(QSqlDatabase&         database,
                                                   DocumentLibraryScope& scope,
                                                   const QString&        nodeId)
    : m_database(database)
    , m_scope(scope)
    , m_nodeId(nodeId)
{
}

bool DocumentFolderRepository::list(const QString& vesselId, QList<DocumentFolder>* folders)
{
    m_errorString.clear();
    folders->clear();

    // §4: a vessel never sees another vessel's library. Asked before the
    // query rather than filtered after it, so there is no moment at which
    // another vessel's rows are in this process's memory.
    bool visible = false;
    if (!m_scope.maySee(vesselId, &visible)) {
        m_errorString = m_scope.errorString();
        return false;
    }
    if (!visible) {
        return true;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1 FROM document_folder"
                                 " WHERE is_deleted = 0 AND %2"
                                 " ORDER BY position, name COLLATE NOCASE")
                      .arg(kColumns, DocumentSql::libraryCondition()));
    DocumentSql::bindLibraryCondition(query, vesselId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the folders:\n%1").arg(query.lastError().text());
        return false;
    }

    while (query.next()) {
        folders->append(folderFromRow(query));
    }
    return true;
}

bool DocumentFolderRepository::findById(const QString& id, std::optional<DocumentFolder>* folder)
{
    m_errorString.clear();
    folder->reset();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1 FROM document_folder"
                                 " WHERE id = ? AND is_deleted = 0")
                      .arg(kColumns));
    query.addBindValue(id);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the folder:\n%1").arg(query.lastError().text());
        return false;
    }
    if (!query.next()) {
        return true; // gone: a successful "no"
    }

    const DocumentFolder found = folderFromRow(query);

    // The visibility rule again, because an id can be asked for directly —
    // from a remembered selection, or a stale menu — and must not be a way
    // round it (§4).
    bool visible = false;
    if (!m_scope.maySee(found.vesselId, &visible)) {
        m_errorString = m_scope.errorString();
        return false;
    }
    if (visible) {
        *folder = found;
    }
    return true;
}

bool DocumentFolderRepository::checkMayEdit(const QString& vesselId)
{
    bool editable = false;
    if (!m_scope.mayEdit(vesselId, &editable)) {
        m_errorString = m_scope.errorString();
        return false;
    }
    if (!editable) {
        m_errorString = DocumentLibraryScope::refusalFor(vesselId);
        return false;
    }
    return true;
}

int DocumentFolderRepository::nextPosition(const QString& vesselId, const QString& parentId)
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT COALESCE(MAX(position), -1) + 1 FROM document_folder"
                                 " WHERE is_deleted = 0 AND %1 AND %2")
                      .arg(DocumentSql::libraryCondition(), DocumentSql::siblingCondition()));
    DocumentSql::bindLibraryCondition(query, vesselId);
    DocumentSql::bindSiblingCondition(query, parentId);

    // A failure here is not worth refusing the whole create over: the folder
    // simply lands at 0 and can be moved. Reported nowhere because there is
    // nothing a person could do about it.
    return (query.exec() && query.next()) ? query.value(0).toInt() : 0;
}

bool DocumentFolderRepository::create(const QString& vesselId, const QString& parentId,
                                      const QString& name, QString* newId)
{
    m_errorString.clear();

    if (name.trimmed().isEmpty()) {
        m_errorString = QStringLiteral("A folder needs a name.");
        return false;
    }
    if (!checkMayEdit(vesselId)) {
        return false;
    }

    // A parent must exist and be in the same library, or the new folder would
    // be in a branch nothing shows.
    if (!parentId.isEmpty()) {
        std::optional<DocumentFolder> parent;
        if (!findById(parentId, &parent)) {
            return false;
        }
        if (!parent.has_value()) {
            m_errorString = QStringLiteral("That folder is no longer there.");
            return false;
        }
        if (parent->vesselId != vesselId) {
            m_errorString = QStringLiteral("A folder cannot be put in another library.");
            return false;
        }
    }

    DocumentFolder folder;
    folder.vesselId = vesselId;
    folder.parentId = parentId;
    folder.name     = name.trimmed();
    folder.position = nextPosition(vesselId, parentId);
    return insert(folder, newId);
}

bool DocumentFolderRepository::insert(const DocumentFolder& folder, QString* newId)
{
    m_errorString.clear();

    // Checked here too, not only in create(): this is the entry point
    // DocumentStandardFolders uses, and §4 says the repository is what
    // refuses.
    if (!checkMayEdit(folder.vesselId)) {
        return false;
    }

    const QString id  = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString now = DocumentSql::nowUtc();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "INSERT INTO document_folder"
        " (id, vessel_id, parent_id, name, position, standard_folder_id,"
        "  created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0, ?, 1)"));
    query.addBindValue(id);
    query.addBindValue(DocumentSql::nullableText(folder.vesselId));
    query.addBindValue(DocumentSql::nullableText(folder.parentId));
    query.addBindValue(folder.name);
    query.addBindValue(folder.position);
    query.addBindValue(DocumentSql::nullableText(folder.standardFolderId));
    query.addBindValue(now);
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(now);
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(m_nodeId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not create the folder:\n%1").arg(query.lastError().text());
        return false;
    }
    if (newId != nullptr) {
        *newId = id;
    }
    return true;
}

bool DocumentFolderRepository::findEditable(const QString& folderId, DocumentFolder* folder)
{
    m_errorString.clear();

    std::optional<DocumentFolder> existing;
    if (!findById(folderId, &existing)) {
        return false;
    }
    if (!existing.has_value()) {
        // Gone, or in a library this installation cannot see — which is the
        // same answer on purpose: a vessel must not be able to tell the two
        // apart, or the message itself would say that another vessel has a
        // folder by that id (§4).
        m_errorString = QStringLiteral("This folder is no longer there.");
        return false;
    }
    if (!checkMayEdit(existing->vesselId)) {
        return false;
    }
    *folder = *existing;
    return true;
}

bool DocumentFolderRepository::mayEdit(const QString& vesselId, bool* editable)
{
    m_errorString.clear();
    if (!m_scope.mayEdit(vesselId, editable)) {
        m_errorString = m_scope.errorString();
        return false;
    }
    return true;
}

bool DocumentFolderRepository::rename(const QString& folderId, const QString& name)
{
    m_errorString.clear();

    if (name.trimmed().isEmpty()) {
        m_errorString = QStringLiteral("A folder needs a name.");
        return false;
    }

    DocumentFolder existing;
    if (!findEditable(folderId, &existing)) {
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE document_folder SET"
                                 "  name = ?, updated_at = ?, updated_by = ?,"
                                 "  revision = revision + 1"
                                 " WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(name.trimmed());
    query.addBindValue(DocumentSql::nowUtc());
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(folderId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not rename the folder:\n%1").arg(query.lastError().text());
        return false;
    }
    return query.numRowsAffected() > 0;
}

QString DocumentFolderRepository::errorString() const
{
    return m_errorString;
}
