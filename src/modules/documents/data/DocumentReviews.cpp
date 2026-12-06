#include "modules/documents/data/DocumentReviews.h"

#include "modules/documents/data/DocumentSql.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {

// A calendar date, stored as YYYY-MM-DD and timezone-free (CLAUDE.md §6.3):
// the day somebody reviewed a manual is a date, not an instant.
QDate dateFromText(const QString& text)
{
    return QDate::fromString(text, Qt::ISODate);
}

} // namespace

DocumentReviews::DocumentReviews(QSqlDatabase& database, const QString& nodeId)
    : m_database(database)
    , m_nodeId(nodeId)
{
}

bool DocumentReviews::listFor(const QString& documentId, QList<DocumentReview>* reviews)
{
    m_errorString.clear();
    reviews->clear();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT id, document_id, reviewed_on, note"
                                 " FROM document_review"
                                 " WHERE document_id = ? AND is_deleted = 0"
                                 " ORDER BY reviewed_on DESC"));
    query.addBindValue(documentId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the reviews:\n%1").arg(query.lastError().text());
        return false;
    }
    while (query.next()) {
        DocumentReview review;
        review.id         = query.value(0).toString();
        review.documentId = query.value(1).toString();
        review.reviewedOn = dateFromText(query.value(2).toString());
        review.note       = query.value(3).toString();
        reviews->append(review);
    }
    return true;
}

bool DocumentReviews::latestDates(QHash<QString, QDate>* byDocument)
{
    m_errorString.clear();
    byDocument->clear();

    // MAX() on a YYYY-MM-DD text column is the latest date, because that form
    // sorts as text exactly as it sorts as a date — which is the reason
    // CLAUDE.md §6.3 fixes the form.
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT document_id, MAX(reviewed_on) FROM document_review"
                                 " WHERE is_deleted = 0 GROUP BY document_id"));

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the reviews:\n%1").arg(query.lastError().text());
        return false;
    }
    while (query.next()) {
        byDocument->insert(query.value(0).toString(), dateFromText(query.value(1).toString()));
    }
    return true;
}

bool DocumentReviews::record(const QString& documentId, const QDate& reviewedOn,
                             const QString& note, QString* newId)
{
    m_errorString.clear();

    if (!reviewedOn.isValid()) {
        m_errorString = QStringLiteral("A review needs the date it was carried out.");
        return false;
    }

    const QString id  = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString now = DocumentSql::nowUtc();

    QSqlQuery insert(m_database);
    insert.prepare(QStringLiteral(
        "INSERT INTO document_review"
        " (id, document_id, reviewed_on, note,"
        "  created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES (?, ?, ?, ?, ?, ?, ?, ?, 0, ?, 1)"));
    insert.addBindValue(id);
    insert.addBindValue(documentId);
    insert.addBindValue(reviewedOn.toString(Qt::ISODate));
    insert.addBindValue(DocumentSql::nullableText(note.trimmed()));
    insert.addBindValue(now);
    insert.addBindValue(DocumentSql::systemUser());
    insert.addBindValue(now);
    insert.addBindValue(DocumentSql::systemUser());
    insert.addBindValue(m_nodeId);

    if (!insert.exec()) {
        m_errorString =
            QStringLiteral("Could not record the review:\n%1").arg(insert.lastError().text());
        return false;
    }
    if (newId != nullptr) {
        *newId = id;
    }
    return true;
}

QString DocumentReviews::errorString() const
{
    return m_errorString;
}
