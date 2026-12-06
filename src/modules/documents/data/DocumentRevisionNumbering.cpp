#include "modules/documents/data/DocumentRevisionNumbering.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

DocumentRevisionNumbering::DocumentRevisionNumbering(QSqlDatabase& database)
    : m_database(database)
{
}

bool DocumentRevisionNumbering::read(const QString& highestSql, const QString& firstSql,
                                     const QString& id, int* number)
{
    m_errorString.clear();

    // Both questions in one statement: what has been published, and where
    // this document starts counting.
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT (%1), (%2)").arg(highestSql, firstSql));
    query.addBindValue(id);
    query.addBindValue(id);

    if (!query.exec() || !query.next()) {
        m_errorString = QStringLiteral("Could not work out the next revision number:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    // Something is published already: carry on from the highest.
    if (!query.value(0).isNull()) {
        *number = query.value(0).toInt() + 1;
        return true;
    }

    // Nothing published yet, so this is the first issue and it takes the
    // document's starting number (§6).
    if (query.value(1).isNull()) {
        // No document behind it at all. Refused rather than defaulted: a
        // silent 0 here would be a first issue numbered by accident, and a
        // revision number is not something to guess at.
        m_errorString = QStringLiteral(
            "Could not work out the next revision number: the document is no longer there.");
        return false;
    }
    *number = query.value(1).toInt();
    return true;
}

bool DocumentRevisionNumbering::nextForPage(const QString& pageId, int* number)
{
    return read(
        QStringLiteral("SELECT MAX(number) FROM document_page_revision WHERE page_id = ?"),
        // The page's document, which is where its starting number is kept.
        QStringLiteral("SELECT s.first_revision_number FROM document_space s"
                       " JOIN document_page p ON p.space_id = s.id WHERE p.id = ?"),
        pageId, number);
}

bool DocumentRevisionNumbering::nextForDocument(const QString& documentId, int* number)
{
    return read(
        QStringLiteral("SELECT MAX(number) FROM document_space_revision WHERE space_id = ?"),
        QStringLiteral("SELECT first_revision_number FROM document_space WHERE id = ?"),
        documentId, number);
}

QString DocumentRevisionNumbering::errorString() const
{
    return m_errorString;
}
