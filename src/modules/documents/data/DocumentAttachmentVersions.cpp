#include "modules/documents/data/DocumentAttachmentVersions.h"

#include "modules/documents/data/DocumentSql.h"

#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {

// Positional, read back positionally. Anything new goes on the END.
const QString kColumns =
    QStringLiteral("id, attachment_id, sequence, size_bytes, mime_type, original_file_name,"
                   " note, created_at, created_by");

DocumentAttachmentVersion fromRow(const QSqlQuery& query)
{
    DocumentAttachmentVersion version;
    version.id               = query.value(0).toString();
    version.attachmentId     = query.value(1).toString();
    version.sequence         = query.value(2).toInt();
    version.sizeBytes        = query.value(3).toLongLong();
    version.mimeType         = query.value(4).toString();
    version.originalFileName = query.value(5).toString();
    version.note             = query.value(6).toString();
    version.createdAtUtc     = DocumentSql::fromUtcText(query.value(7).toString());
    version.createdBy        = query.value(8).toString();
    return version;
}

} // namespace

DocumentAttachmentVersions::DocumentAttachmentVersions(QSqlDatabase&  database,
                                                       const QString& nodeId)
    : m_database(database)
    , m_nodeId(nodeId)
{
}

bool DocumentAttachmentVersions::list(const QString&                    attachmentId,
                                      QList<DocumentAttachmentVersion>* versions)
{
    m_errorString.clear();
    versions->clear();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1 FROM document_attachment_version"
                                 " WHERE attachment_id = ? AND is_deleted = 0"
                                 " ORDER BY sequence DESC")
                      .arg(kColumns));
    query.addBindValue(attachmentId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the versions:\n%1").arg(query.lastError().text());
        return false;
    }
    while (query.next()) {
        versions->append(fromRow(query));
    }
    return true;
}

bool DocumentAttachmentVersions::find(const QString&                            versionId,
                                      std::optional<DocumentAttachmentVersion>* version)
{
    m_errorString.clear();
    version->reset();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1 FROM document_attachment_version"
                                 " WHERE id = ? AND is_deleted = 0")
                      .arg(kColumns));
    query.addBindValue(versionId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the version:\n%1").arg(query.lastError().text());
        return false;
    }
    if (query.next()) {
        *version = fromRow(query);
    }
    return true;
}

bool DocumentAttachmentVersions::data(const QString& versionId, QByteArray* data)
{
    m_errorString.clear();
    data->clear();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "SELECT data FROM document_attachment_version WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(versionId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the file:\n%1").arg(query.lastError().text());
        return false;
    }
    if (!query.next()) {
        m_errorString = QStringLiteral("That version of the file is no longer there.");
        return false;
    }
    *data = query.value(0).toByteArray();
    return true;
}

bool DocumentAttachmentVersions::insertNext(const QString& attachmentId,
                                            const QString& fileName, const QByteArray& data,
                                            const QString& mimeType, const QString& note,
                                            QString* newId)
{
    m_errorString.clear();

    QList<DocumentAttachmentVersion> existing;
    if (!list(attachmentId, &existing)) {
        return false;
    }
    // Newest first, so one past the first.
    const int sequence = existing.isEmpty() ? 1 : existing.first().sequence + 1;

    const QString id  = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString now = DocumentSql::nowUtc();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "INSERT INTO document_attachment_version"
        " (id, attachment_id, sequence, data, size_bytes, mime_type, original_file_name, note,"
        "  created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0, ?, 1)"));
    query.addBindValue(id);
    query.addBindValue(attachmentId);
    query.addBindValue(sequence);
    query.addBindValue(data);
    // Written next to the blob rather than asked of it later: reading a
    // 25 MB file to find out how big it is is not the way to fill in a list.
    query.addBindValue(static_cast<qint64>(data.size()));
    query.addBindValue(DocumentSql::nullableText(mimeType));
    query.addBindValue(QFileInfo(fileName).fileName());
    query.addBindValue(DocumentSql::nullableText(note.trimmed()));
    query.addBindValue(now);
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(now);
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(m_nodeId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not store the file:\n%1").arg(query.lastError().text());
        return false;
    }
    if (newId != nullptr) {
        *newId = id;
    }
    return true;
}

QString DocumentAttachmentVersions::errorString() const
{
    return m_errorString;
}
