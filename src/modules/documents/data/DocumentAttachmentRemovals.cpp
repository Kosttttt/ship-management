#include "modules/documents/data/DocumentAttachmentRemovals.h"

#include "modules/documents/data/DocumentAttachmentRepository.h"
#include "modules/documents/data/DocumentAttachmentSets.h"
#include "modules/documents/data/DocumentSql.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

DocumentAttachmentRemovals::DocumentAttachmentRemovals(
    QSqlDatabase& database, DocumentAttachmentRepository& attachments,
    DocumentAttachmentSets& sets)
    : m_database(database)
    , m_attachments(attachments)
    , m_sets(sets)
{
}

bool DocumentAttachmentRemovals::setRemovePending(const QString& attachmentId, bool pending)
{
    m_errorString.clear();
    m_deletedOutright = false;

    // §1.5's write rule, asked of the repository that owns it: on a vessel a
    // company space's files are no more removable than its text.
    if (!m_attachments.mayWrite(attachmentId, &m_errorString)) {
        return false;
    }

    bool everPublished = false;
    if (pending && !m_sets.wasEverPublished(attachmentId, &everPublished)) {
        m_errorString = m_sets.errorString();
        return false;
    }

    QSqlQuery query(m_database);
    if (pending && !everPublished) {
        // Never published, so there is no revision for its removal to be
        // recorded in. It goes now — soft-deleted, like everything else in
        // this project (CLAUDE.md §6.4), so the row is still there for an
        // audit trail and for a future sync to replicate.
        query.prepare(QStringLiteral("UPDATE document_attachment SET"
                                     "  is_deleted = 1, updated_at = ?, updated_by = ?,"
                                     "  revision = revision + 1"
                                     " WHERE id = ? AND is_deleted = 0"));
        m_deletedOutright = true;
    } else {
        query.prepare(QStringLiteral("UPDATE document_attachment SET"
                                     "  remove_pending = ?, updated_at = ?, updated_by = ?,"
                                     "  revision = revision + 1"
                                     " WHERE id = ? AND is_deleted = 0"));
        query.addBindValue(pending ? 1 : 0);
    }
    query.addBindValue(DocumentSql::nowUtc());
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(attachmentId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not remove the file:\n%1").arg(query.lastError().text());
        return false;
    }
    return query.numRowsAffected() > 0;
}
