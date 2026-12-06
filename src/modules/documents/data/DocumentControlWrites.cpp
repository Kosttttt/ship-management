#include "modules/documents/data/DocumentControlWrites.h"

#include "core/TransactionScope.h"
#include "modules/documents/data/DocumentAppliesTo.h"
#include "modules/documents/data/DocumentReviews.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/data/DocumentSql.h"

#include <QMetaType>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {

// A review interval of 0 or less is "no periodic review", which the column
// stores as NULL (§3.6) rather than as a 0 that would read as "every no
// months".
QVariant nullableMonths(int months)
{
    return months > 0 ? QVariant(months) : QVariant(QMetaType(QMetaType::Int));
}

} // namespace

DocumentControlWrites::DocumentControlWrites(QSqlDatabase&            database,
                                             DocumentSpaceRepository& documents,
                                             DocumentAppliesTo&       appliesTo,
                                             DocumentReviews&         reviews)
    : m_database(database)
    , m_documents(documents)
    , m_appliesTo(appliesTo)
    , m_reviews(reviews)
{
}

bool DocumentControlWrites::saveProperties(const QString&     documentId,
                                           const Properties&  properties)
{
    m_errorString.clear();

    DocumentSpace existing;
    if (!m_documents.findEditable(documentId, &existing)) {
        m_errorString = m_documents.errorString();
        return false;
    }

    // §3.1: "Applies to" is a Company library question. A vessel library
    // document applies to its own vessel by definition, so the mode is held
    // at All there and the dialog does not show the choice.
    const bool      company = !existing.isVesselSpace();
    const AppliesTo mode    = company ? properties.appliesTo : AppliesTo::All;

    TransactionScope transaction(m_database);
    if (!transaction.isOpen()) {
        m_errorString = QStringLiteral("Could not start writing:\n%1")
                            .arg(m_database.lastError().text());
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE document_space SET"
                                 "  document_number = ?, owner_department_id = ?,"
                                 "  applies_to = ?, review_interval_months = ?,"
                                 "  updated_at = ?, updated_by = ?, revision = revision + 1"
                                 " WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(DocumentSql::nullableText(properties.documentNumber.trimmed()));
    query.addBindValue(DocumentSql::nullableText(properties.ownerDepartmentId));
    query.addBindValue(appliesToCode(mode));
    query.addBindValue(nullableMonths(properties.reviewIntervalMonths));
    query.addBindValue(DocumentSql::nowUtc());
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(documentId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not save the document's properties:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    // The ticked rows are cleared whichever mode was chosen: "All vessels"
    // with a list of ticked types still sitting beside it would come back as
    // soon as somebody chose Types again, which is not what they ticked.
    const QStringList typeIds   = mode == AppliesTo::Types ? properties.typeIds : QStringList();
    const QStringList vesselIds = mode == AppliesTo::Vessels ? properties.vesselIds
                                                             : QStringList();
    if (!m_appliesTo.replace(documentId, typeIds, vesselIds)) {
        m_errorString = m_appliesTo.errorString();
        return false;
    }

    if (!transaction.commit()) {
        m_errorString = QStringLiteral("Could not save the document's properties:\n%1")
                            .arg(m_database.lastError().text());
        return false;
    }
    return true;
}

bool DocumentControlWrites::archive(const QString& documentId, const QString& reason)
{
    m_errorString.clear();

    if (reason.trimmed().isEmpty()) {
        m_errorString = QStringLiteral(
            "Say why this document is being archived. It is kept as a record, and the reason "
            "is part of it.");
        return false;
    }

    DocumentSpace existing;
    if (!m_documents.findArchivable(documentId, &existing)) {
        m_errorString = m_documents.errorString();
        return false;
    }
    if (existing.isArchived()) {
        m_errorString = QStringLiteral("This document is already archived.");
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE document_space SET"
                                 "  archived_at = ?, archived_reason = ?,"
                                 "  updated_at = ?, updated_by = ?, revision = revision + 1"
                                 " WHERE id = ? AND is_deleted = 0"));
    const QString now = DocumentSql::nowUtc();
    query.addBindValue(now);
    query.addBindValue(reason.trimmed());
    query.addBindValue(now);
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(documentId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not archive the document:\n%1").arg(query.lastError().text());
        return false;
    }
    // **Nothing else is touched**: the revisions, the pages and the files
    // stay exactly as they are (§3.5). Archiving is not deletion.
    return query.numRowsAffected() > 0;
}

bool DocumentControlWrites::unarchive(const QString& documentId)
{
    m_errorString.clear();

    DocumentSpace existing;
    if (!m_documents.findArchivable(documentId, &existing)) {
        m_errorString = m_documents.errorString();
        return false;
    }
    if (!existing.isArchived()) {
        m_errorString = QStringLiteral("This document is not archived.");
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE document_space SET"
                                 "  archived_at = NULL,"
                                 "  updated_at = ?, updated_by = ?, revision = revision + 1"
                                 " WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(DocumentSql::nowUtc());
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(documentId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not bring the document back:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    return query.numRowsAffected() > 0;
}

bool DocumentControlWrites::recordReview(const QString& documentId, const QDate& reviewedOn,
                                         const QString& note)
{
    m_errorString.clear();

    DocumentSpace existing;
    if (!m_documents.findEditable(documentId, &existing)) {
        m_errorString = m_documents.errorString();
        return false;
    }

    if (!m_reviews.record(documentId, reviewedOn, note)) {
        m_errorString = m_reviews.errorString();
        return false;
    }
    return true;
}

QString DocumentControlWrites::errorString() const
{
    return m_errorString;
}
