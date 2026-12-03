#include "modules/documents/data/DocumentFileVersions.h"

#include "modules/documents/data/DocumentSql.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {

// Positional, and read back positionally in versionFromRow(). Anything new
// goes on the END of this list.
//
// The published revision number comes from the LEFT JOIN rather than from a
// column: document_space_revision.file_version_id is what says a version was
// published, so asking it is asking the record. A number copied onto the
// version row would be a second answer, free to disagree (CLAUDE.md §6.7).
const QString kColumns =
    QStringLiteral("v.id, v.space_id, v.sequence, v.size_bytes, v.mime_type,"
                   " v.original_file_name, v.label, v.note, v.created_at, r.number");

const QString kFrom =
    QStringLiteral(" FROM document_file_version v"
                   " LEFT JOIN document_space_revision r"
                   "   ON r.file_version_id = v.id AND r.is_deleted = 0");

DocumentFileVersion versionFromRow(const QSqlQuery& query)
{
    DocumentFileVersion version;
    version.id               = query.value(0).toString();
    version.spaceId          = query.value(1).toString();
    version.sequence         = query.value(2).toInt();
    version.sizeBytes        = query.value(3).toLongLong();
    version.mimeType         = query.value(4).toString();
    version.originalFileName = query.value(5).toString();
    version.label            = query.value(6).toString();
    version.note             = query.value(7).toString();
    version.uploadedAt       = DocumentSql::fromUtcText(query.value(8).toString());

    // NULL means "not published yet", which is exactly what the absent
    // optional means.
    if (!query.value(9).isNull()) {
        version.publishedAs = query.value(9).toInt();
    }
    return version;
}

} // namespace

DocumentFileVersions::DocumentFileVersions(QSqlDatabase& database, const QString& nodeId)
    : m_database(database)
    , m_nodeId(nodeId)
{
}

bool DocumentFileVersions::list(const QString& spaceId, QList<DocumentFileVersion>* versions)
{
    m_errorString.clear();
    versions->clear();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1%2"
                                 " WHERE v.space_id = ? AND v.is_deleted = 0"
                                 " ORDER BY v.sequence DESC")
                      .arg(kColumns, kFrom));
    query.addBindValue(spaceId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read the file's versions:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    while (query.next()) {
        versions->append(versionFromRow(query));
    }
    return true;
}

bool DocumentFileVersions::find(const QString&                      versionId,
                                std::optional<DocumentFileVersion>* version)
{
    m_errorString.clear();
    version->reset();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1%2 WHERE v.id = ? AND v.is_deleted = 0")
                      .arg(kColumns, kFrom));
    query.addBindValue(versionId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the version:\n%1").arg(query.lastError().text());
        return false;
    }
    if (query.next()) {
        *version = versionFromRow(query);
    }
    return true;
}

bool DocumentFileVersions::data(const QString& versionId, QByteArray* data)
{
    m_errorString.clear();
    data->clear();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT data FROM document_file_version"
                                 " WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(versionId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the file:\n%1").arg(query.lastError().text());
        return false;
    }
    if (!query.next()) {
        m_errorString = QStringLiteral("This version of the file is no longer there.");
        return false;
    }
    *data = query.value(0).toByteArray();
    return true;
}

bool DocumentFileVersions::insertNext(const QString& spaceId, const QString& fileName,
                                      const QByteArray& data, const QString& mimeType,
                                      const QString& label, const QString& note,
                                      QString* newId)
{
    m_errorString.clear();

    if (data.isEmpty()) {
        // Refused here as well as in the service: an empty blob would be a
        // version of a file with nothing in it, which nothing downstream
        // could tell from a failed read.
        m_errorString = QStringLiteral("That file is empty, so there is nothing to upload.");
        return false;
    }

    // One past the highest, never a count of the rows: a number that was
    // reused would make two versions call themselves v2, and a record does
    // not survive that.
    QSqlQuery next(m_database);
    next.prepare(QStringLiteral("SELECT COALESCE(MAX(sequence), 0) + 1"
                                " FROM document_file_version WHERE space_id = ?"));
    next.addBindValue(spaceId);
    if (!next.exec() || !next.next()) {
        m_errorString = QStringLiteral("Could not work out the next version number:\n%1")
                            .arg(next.lastError().text());
        return false;
    }
    const int sequence = next.value(0).toInt();

    const QString id  = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString now = DocumentSql::nowUtc();

    QSqlQuery insert(m_database);
    insert.prepare(QStringLiteral(
        "INSERT INTO document_file_version"
        " (id, space_id, sequence, data, size_bytes, mime_type, original_file_name,"
        "  label, note, created_at, created_by, updated_at, updated_by, is_deleted,"
        "  origin_node, revision)"
        " VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0, ?, 1)"));
    insert.addBindValue(id);
    insert.addBindValue(spaceId);
    insert.addBindValue(sequence);
    insert.addBindValue(data);
    insert.addBindValue(static_cast<qint64>(data.size()));
    insert.addBindValue(DocumentSql::nullableText(mimeType));
    insert.addBindValue(fileName);
    insert.addBindValue(DocumentSql::nullableText(label));
    insert.addBindValue(DocumentSql::nullableText(note));
    insert.addBindValue(now);
    insert.addBindValue(DocumentSql::systemUser());
    insert.addBindValue(now);
    insert.addBindValue(DocumentSql::systemUser());
    insert.addBindValue(m_nodeId);

    if (!insert.exec()) {
        m_errorString = QStringLiteral("Could not store the file:\n%1")
                            .arg(insert.lastError().text());
        return false;
    }
    if (newId != nullptr) {
        *newId = id;
    }
    return true;
}

QString DocumentFileVersions::errorString() const
{
    return m_errorString;
}
