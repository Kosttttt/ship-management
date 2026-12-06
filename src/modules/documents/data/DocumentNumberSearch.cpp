#include "modules/documents/data/DocumentNumberSearch.h"

#include "modules/documents/data/DocumentSearchTerms.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

DocumentNumberSearch::DocumentNumberSearch(QSqlDatabase& database)
    : m_database(database)
{
}

bool DocumentNumberSearch::matching(const QStringList& terms, const QStringList& documentIds,
                                    QList<Match>* matches)
{
    m_errorString.clear();
    matches->clear();

    QSqlQuery query(m_database);
    query.prepare(
        QStringLiteral("SELECT id, name, document_number FROM document_space"
                       " WHERE is_deleted = 0 AND id IN (%1)"
                       "   AND COALESCE(document_number, '') != '' AND %2"
                       " ORDER BY document_number COLLATE NOCASE")
            .arg(DocumentSearchTerms::placeholders(documentIds.size()),
                 DocumentSearchTerms::allWordsCondition(
                     QStringLiteral("document_number LIKE ?"), terms.size())));
    for (const QString& documentId : documentIds) {
        query.addBindValue(documentId);
    }
    DocumentSearchTerms::bindLikeTerms(query, terms, 1);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not search the document numbers:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    while (query.next()) {
        matches->append({query.value(0).toString(), query.value(1).toString(),
                         query.value(2).toString()});
    }
    return true;
}

bool DocumentNumberSearch::all(const QStringList&       documentIds,
                               QHash<QString, QString>* byDocument)
{
    m_errorString.clear();
    byDocument->clear();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT id, document_number FROM document_space"
                                 " WHERE is_deleted = 0 AND id IN (%1)")
                      .arg(DocumentSearchTerms::placeholders(documentIds.size())));
    for (const QString& documentId : documentIds) {
        query.addBindValue(documentId);
    }

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read the document numbers:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    while (query.next()) {
        byDocument->insert(query.value(0).toString(), query.value(1).toString());
    }
    return true;
}
