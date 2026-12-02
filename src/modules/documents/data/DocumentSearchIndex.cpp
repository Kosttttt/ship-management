#include "modules/documents/data/DocumentSearchIndex.h"

#include "modules/documents/domain/DocumentBlocks.h"

#include <QList>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

DocumentSearchIndex::DocumentSearchIndex(QSqlDatabase& database)
    : m_database(database)
{
}

bool DocumentSearchIndex::indexRevision(const QString& pageRevisionId, const QString& pageId,
                                        const QString& content)
{
    m_errorString.clear();

    const QString text = DocumentBlocks::plainText(content);

    QSqlQuery update(m_database);
    update.prepare(
        QStringLiteral("UPDATE document_page_revision SET plain_text = ? WHERE id = ?"));
    update.addBindValue(text);
    update.addBindValue(pageRevisionId);

    if (!update.exec()) {
        m_errorString = QStringLiteral("Could not store the revision's text:\n%1")
                            .arg(update.lastError().text());
        return false;
    }

    // The index row is replaced rather than added to, so filling a revision
    // in twice cannot index it twice.
    QSqlQuery remove(m_database);
    remove.prepare(
        QStringLiteral("DELETE FROM document_revision_text WHERE page_revision_id = ?"));
    remove.addBindValue(pageRevisionId);
    if (!remove.exec()) {
        m_errorString = QStringLiteral("Could not clear the old index row:\n%1")
                            .arg(remove.lastError().text());
        return false;
    }

    QSqlQuery insert(m_database);
    insert.prepare(
        QStringLiteral("INSERT INTO document_revision_text (page_revision_id, page_id, body)"
                       " VALUES (?, ?, ?)"));
    insert.addBindValue(pageRevisionId);
    insert.addBindValue(pageId);
    insert.addBindValue(text);

    if (!insert.exec()) {
        m_errorString =
            QStringLiteral("Could not index the revision:\n%1").arg(insert.lastError().text());
        return false;
    }
    return true;
}

bool DocumentSearchIndex::fillInMissing(int* filledIn)
{
    m_errorString.clear();
    if (filledIn != nullptr) {
        *filledIn = 0;
    }

    QSqlQuery query(m_database);
    // Both halves of "missing": a revision published before migration 015
    // has no plain text at all, and one whose index row has gone — a database
    // restored from somewhere, a future sync that inserted a revision without
    // indexing it — has the text but nothing to find it by. Asking for both
    // makes the index repair itself, which is what makes it safe to have an
    // index at all.
    if (!query.exec(QStringLiteral(
            "SELECT r.id, r.page_id, r.content FROM document_page_revision r"
            " WHERE r.is_deleted = 0"
            "   AND (r.plain_text IS NULL"
            "        OR NOT EXISTS (SELECT 1 FROM document_revision_text t"
            "                        WHERE t.page_revision_id = r.id))"))) {
        m_errorString = QStringLiteral("Could not look for unindexed revisions:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    struct Pending {
        QString revisionId;
        QString pageId;
        QString content;
    };

    // Read out first, because indexing writes to the same table this is
    // reading from.
    QList<Pending> pending;
    while (query.next()) {
        pending.append({query.value(0).toString(), query.value(1).toString(),
                        query.value(2).toString()});
    }

    for (const Pending& revision : pending) {
        if (!indexRevision(revision.revisionId, revision.pageId, revision.content)) {
            return false;
        }
    }
    if (filledIn != nullptr) {
        *filledIn = static_cast<int>(pending.size());
    }
    return true;
}

QString DocumentSearchIndex::errorString() const
{
    return m_errorString;
}
