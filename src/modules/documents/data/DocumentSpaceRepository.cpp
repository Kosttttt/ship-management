#include "modules/documents/data/DocumentSpaceRepository.h"

#include "modules/documents/data/DocumentLibraryScope.h"
#include "modules/documents/data/DocumentSql.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {

// Positional, and read back positionally in documentFromRow(). Anything new
// goes on the END of this list, never into the middle: inserting a column
// anywhere else shifts every field after it by one, and nothing about that
// mistake looks wrong at a glance.
const QString kColumns =
    QStringLiteral("id, name, kind, vessel_id, description, position, folder_id,"
                   " document_number, owner_department_id, applies_to,"
                   " review_interval_months, first_revision_number,"
                   " archived_at, archived_reason");

DocumentSpace documentFromRow(const QSqlQuery& query)
{
    DocumentSpace document;
    document.id   = query.value(0).toString();
    document.name = query.value(1).toString();
    document.kind = kindFromCode(query.value(2).toString());
    // NULL reads back as an empty QString, which is what "the Company
    // library" and "the top level of its library" mean here.
    document.vesselId    = query.value(3).toString();
    document.description = query.value(4).toString();
    document.position    = query.value(5).toInt();
    document.folderId    = query.value(6).toString();

    // The control data of document-control-register-spec.md §3.1 and §6.
    document.documentNumber     = query.value(7).toString();
    document.ownerDepartmentId  = query.value(8).toString();
    document.appliesTo          = appliesToFromCode(query.value(9).toString());
    // A NULL interval reads back as 0, which is this struct's "no periodic
    // review" — the one reading the domain asks about (§3.6).
    document.reviewIntervalMonths = query.value(10).toInt();
    document.firstRevisionNumber  = query.value(11).toInt();
    document.archivedAtUtc        = DocumentSql::fromUtcText(query.value(12).toString());
    document.archivedReason       = query.value(13).toString();
    return document;
}

// §3.5: archived documents are left out unless the reader asked for them.
// Written as a number for the same reason as DocumentSql::libraryCondition()
// — an integer parameter cannot arrive as NULL.
QString archiveCondition()
{
    return QStringLiteral("(? = 1 OR archived_at IS NULL)");
}

} // namespace

DocumentSpaceRepository::DocumentSpaceRepository(QSqlDatabase&         database,
                                                 DocumentLibraryScope& scope,
                                                 const QString&        nodeId)
    : m_database(database)
    , m_scope(scope)
    , m_nodeId(nodeId)
{
}

bool DocumentSpaceRepository::list(QList<DocumentSpace>* documents, bool includeArchived)
{
    m_errorString.clear();
    documents->clear();

    // The libraries this installation may see, asked of the one place that
    // decides it (§4). Reading the whole table and filtering afterwards is
    // how another vessel's rows end up in this process's memory.
    QList<DocumentLibrary> libraries;
    if (!m_scope.libraries(&libraries)) {
        m_errorString = m_scope.errorString();
        return false;
    }

    for (const DocumentLibrary& library : libraries) {
        QList<DocumentSpace> inLibrary;
        if (!listIn(library.vesselId, &inLibrary, includeArchived)) {
            return false;
        }
        documents->append(inLibrary);
    }
    return true;
}

bool DocumentSpaceRepository::listIn(const QString& vesselId, QList<DocumentSpace>* documents,
                                     bool includeArchived)
{
    m_errorString.clear();
    documents->clear();

    bool visible = false;
    if (!m_scope.maySee(vesselId, &visible)) {
        m_errorString = m_scope.errorString();
        return false;
    }
    if (!visible) {
        return true; // a vessel never sees another vessel's library (§4)
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1 FROM document_space"
                                 " WHERE is_deleted = 0 AND %2 AND %3"
                                 " ORDER BY position, name COLLATE NOCASE")
                      .arg(kColumns, DocumentSql::libraryCondition(), archiveCondition()));
    DocumentSql::bindLibraryCondition(query, vesselId);
    query.addBindValue(includeArchived ? 1 : 0);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the documents:\n%1").arg(query.lastError().text());
        return false;
    }
    while (query.next()) {
        documents->append(documentFromRow(query));
    }
    return true;
}

bool DocumentSpaceRepository::findById(const QString& id, std::optional<DocumentSpace>* document)
{
    m_errorString.clear();
    document->reset();

    QSqlQuery query(m_database);
    query.prepare(
        QStringLiteral("SELECT %1 FROM document_space WHERE id = ? AND is_deleted = 0")
            .arg(kColumns));
    query.addBindValue(id);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the document:\n%1").arg(query.lastError().text());
        return false;
    }
    if (!query.next()) {
        return true; // gone: a successful "no"
    }

    const DocumentSpace found = documentFromRow(query);

    // The visibility rule again, because an id can be asked for directly —
    // from a remembered selection, or a stale menu — and must not be a way
    // round it (§4).
    bool visible = false;
    if (!m_scope.maySee(found.vesselId, &visible)) {
        m_errorString = m_scope.errorString();
        return false;
    }
    if (visible) {
        *document = found;
    }
    return true;
}

bool DocumentSpaceRepository::mayEdit(const DocumentSpace& document)
{
    // **An archived document is read-only** (§3.5), asked here as well as in
    // findEditable() above, because these are two different routes to the
    // same question: findEditable() is for a write that starts from an id,
    // and this is for one that already has the document in hand — a page
    // write, a publish, and the screens deciding whether to offer editing at
    // all. A yes here for a withdrawn document would let the editor save into
    // one.
    if (document.isArchived()) {
        return false;
    }

    bool editable = false;
    if (!m_scope.mayEdit(document.vesselId, &editable)) {
        m_errorString = m_scope.errorString();
        return false;
    }
    return editable;
}

bool DocumentSpaceRepository::mayEditLibrary(const QString& vesselId, bool* editable)
{
    m_errorString.clear();
    if (!m_scope.mayEdit(vesselId, editable)) {
        m_errorString = m_scope.errorString();
        return false;
    }
    return true;
}

bool DocumentSpaceRepository::findEditable(const QString& documentId, DocumentSpace* document)
{
    m_errorString.clear();

    std::optional<DocumentSpace> existing;
    if (!findById(documentId, &existing)) {
        return false;
    }
    if (!existing.has_value()) {
        // Gone, or in a library this installation cannot see — the same
        // answer on purpose: a vessel must not be able to tell the two apart,
        // or the message would itself say that another vessel has a document
        // by that id (§4).
        m_errorString = QStringLiteral("This document is no longer there.");
        return false;
    }

    bool editable = false;
    if (!m_scope.mayEdit(existing->vesselId, &editable)) {
        m_errorString = m_scope.errorString();
        return false;
    }
    if (!editable) {
        m_errorString = DocumentLibraryScope::refusalFor(existing->vesselId);
        return false;
    }

    // **An archived document is read-only** (§3.5), and this is the one place
    // that says so. Every write in the module — rename, move, delete,
    // publish, upload, the properties dialog — comes through here, so none of
    // them has to remember, and a screen that greys nothing still cannot
    // change a withdrawn document.
    //
    // Unarchive is the exception, and it asks findArchivable() below rather
    // than this.
    if (existing->isArchived()) {
        m_errorString = QStringLiteral(
            "This document has been archived and cannot be changed.\n\n"
            "Unarchive it first if it is back in use.");
        return false;
    }

    *document = *existing;
    return true;
}

bool DocumentSpaceRepository::findArchivable(const QString& documentId, DocumentSpace* document)
{
    m_errorString.clear();

    std::optional<DocumentSpace> existing;
    if (!findById(documentId, &existing)) {
        return false;
    }
    if (!existing.has_value()) {
        m_errorString = QStringLiteral("This document is no longer there.");
        return false;
    }

    // The same people who may edit the document may archive and unarchive it
    // (§3.5) — but **whether it is archived already is not a reason to
    // refuse**, because Unarchive is the way back out.
    bool editable = false;
    if (!m_scope.mayEdit(existing->vesselId, &editable)) {
        m_errorString = m_scope.errorString();
        return false;
    }
    if (!editable) {
        m_errorString = DocumentLibraryScope::refusalFor(existing->vesselId);
        return false;
    }
    *document = *existing;
    return true;
}

int DocumentSpaceRepository::nextPosition(const QString& vesselId, const QString& folderId)
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT COALESCE(MAX(position), -1) + 1 FROM document_space"
                                 " WHERE is_deleted = 0 AND %1"
                                 "   AND ((? = 1 AND folder_id IS NULL) OR folder_id = ?)")
                      .arg(DocumentSql::libraryCondition()));
    DocumentSql::bindLibraryCondition(query, vesselId);
    // The same integer trick as DocumentSql::siblingCondition(): an empty
    // QString binds as SQL NULL, and `NULL = ''` is unknown rather than true.
    query.addBindValue(folderId.isEmpty() ? 1 : 0);
    query.addBindValue(folderId);

    return (query.exec() && query.next()) ? query.value(0).toInt() : 0;
}

QString DocumentSpaceRepository::errorString() const
{
    return m_errorString;
}
