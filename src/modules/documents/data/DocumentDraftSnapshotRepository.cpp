#include "modules/documents/data/DocumentDraftSnapshotRepository.h"

#include "modules/documents/data/DocumentSql.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {

// The column list, in one place, so reading and writing cannot drift apart.
QString columns()
{
    return QStringLiteral("id, page_id, title, content, reason, taken_at");
}

DocumentDraftSnapshot fromRow(const QSqlQuery& query)
{
    DocumentDraftSnapshot snapshot;
    snapshot.id      = query.value(0).toString();
    snapshot.pageId  = query.value(1).toString();
    snapshot.title   = query.value(2).toString();
    snapshot.content = query.value(3).toString();
    snapshot.reason  = draftSnapshotReasonFromCode(query.value(4).toString());

    // Stored as ISO-8601 UTC; read back as UTC so the screen converts once,
    // where it displays (CLAUDE.md §6.2).
    snapshot.takenAt = QDateTime::fromString(query.value(5).toString(), Qt::ISODate);
    snapshot.takenAt.setTimeSpec(Qt::UTC);
    return snapshot;
}

} // namespace

DocumentDraftSnapshotRepository::DocumentDraftSnapshotRepository(QSqlDatabase& database,
                                                                 const QString& nodeId)
    : m_database(database)
    , m_nodeId(nodeId)
{
}

bool DocumentDraftSnapshotRepository::insert(const QString& pageId, const QString& title,
                                             const QString&      content,
                                             DraftSnapshotReason reason, QString* newId)
{
    const QString id  = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString now = DocumentSql::nowUtc();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "INSERT INTO document_page_draft_snapshot"
        " (id, page_id, title, content, reason, taken_at,"
        "  created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0, ?, 1)"));
    query.addBindValue(id);
    query.addBindValue(pageId);
    query.addBindValue(title);
    query.addBindValue(content);
    query.addBindValue(draftSnapshotReasonCode(reason));
    query.addBindValue(now);
    query.addBindValue(now);
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(now);
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(m_nodeId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not keep an earlier copy of the draft:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    if (newId != nullptr) {
        *newId = id;
    }
    return deleteOldestBeyondLimit(pageId);
}

bool DocumentDraftSnapshotRepository::listFor(const QString&                 pageId,
                                              QList<DocumentDraftSnapshot>* snapshots)
{
    snapshots->clear();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1 FROM document_page_draft_snapshot"
                                 " WHERE page_id = ? AND is_deleted = 0"
                                 " ORDER BY taken_at DESC, rowid DESC")
                      .arg(columns()));
    query.addBindValue(pageId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read the earlier drafts:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    while (query.next()) {
        snapshots->append(fromRow(query));
    }
    return true;
}

bool DocumentDraftSnapshotRepository::newestFor(const QString& pageId, bool* found,
                                                DocumentDraftSnapshot* snapshot)
{
    *found = false;

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1 FROM document_page_draft_snapshot"
                                 " WHERE page_id = ? AND is_deleted = 0"
                                 " ORDER BY taken_at DESC, rowid DESC LIMIT 1")
                      .arg(columns()));
    query.addBindValue(pageId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read the earlier drafts:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    if (query.next()) {
        *found    = true;
        *snapshot = fromRow(query);
    }
    return true;
}

bool DocumentDraftSnapshotRepository::findById(const QString& id, bool* found,
                                               DocumentDraftSnapshot* snapshot)
{
    *found = false;

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1 FROM document_page_draft_snapshot"
                                 " WHERE id = ? AND is_deleted = 0")
                      .arg(columns()));
    query.addBindValue(id);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read that earlier draft:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    if (query.next()) {
        *found    = true;
        *snapshot = fromRow(query);
    }
    return true;
}

// The rolling buffer. Everything but the newest kKeepPerPage goes, rather
// than exactly one row, so a database that somehow holds more — an older
// build, an interrupted write — settles back to five rather than staying
// one over forever.
bool DocumentDraftSnapshotRepository::deleteOldestBeyondLimit(const QString& pageId)
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "DELETE FROM document_page_draft_snapshot"
        " WHERE page_id = ?"
        "   AND id NOT IN (SELECT id FROM document_page_draft_snapshot"
        "                  WHERE page_id = ? AND is_deleted = 0"
        "                  ORDER BY taken_at DESC, rowid DESC LIMIT ?)"));
    query.addBindValue(pageId);
    query.addBindValue(pageId);
    query.addBindValue(kKeepPerPage);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not tidy the earlier drafts:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    return true;
}

QString DocumentDraftSnapshotRepository::errorString() const
{
    return m_errorString;
}
