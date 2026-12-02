#include "modules/documents/data/DocumentAttachmentSets.h"

#include "modules/documents/data/DocumentSql.h"

#include <QHash>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

DocumentAttachmentSets::DocumentAttachmentSets(QSqlDatabase& database, const QString& nodeId)
    : m_database(database)
    , m_nodeId(nodeId)
{
}

bool DocumentAttachmentSets::listForRevision(const QString&              pageRevisionId,
                                             QList<PublishedAttachment>* attachments)
{
    m_errorString.clear();
    attachments->clear();

    if (pageRevisionId.isEmpty()) {
        return true; // never published: an empty set, and not an error
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "SELECT a.id, v.id, a.name, v.sequence"
        " FROM document_page_revision_attachment ra"
        "  JOIN document_attachment_version v ON v.id = ra.attachment_version_id"
        "  JOIN document_attachment a ON a.id = v.attachment_id"
        " WHERE ra.page_revision_id = ? AND ra.is_deleted = 0"
        " ORDER BY a.name COLLATE NOCASE"));
    query.addBindValue(pageRevisionId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read the revision's files:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    while (query.next()) {
        PublishedAttachment published;
        published.attachmentId = query.value(0).toString();
        published.versionId    = query.value(1).toString();
        published.name         = query.value(2).toString();
        published.sequence     = query.value(3).toInt();
        attachments->append(published);
    }
    return true;
}

bool DocumentAttachmentSets::latestRevisionOf(const QString& pageId, QString* pageRevisionId)
{
    pageRevisionId->clear();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT id FROM document_page_revision"
                                 " WHERE page_id = ? AND is_deleted = 0"
                                 " ORDER BY number DESC LIMIT 1"));
    query.addBindValue(pageId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read the page's revisions:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    if (query.next()) {
        *pageRevisionId = query.value(0).toString();
    }
    return true;
}

bool DocumentAttachmentSets::fillPublishedVersions(const QString&             pageId,
                                                   QList<DocumentAttachment>* attachments)
{
    m_errorString.clear();

    QString latest;
    if (!latestRevisionOf(pageId, &latest)) {
        return false;
    }
    if (latest.isEmpty()) {
        return true; // nothing published, so every file on the page is new
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "SELECT v.attachment_id, v.id, v.sequence, v.size_bytes, v.original_file_name"
        " FROM document_page_revision_attachment ra"
        "  JOIN document_attachment_version v ON v.id = ra.attachment_version_id"
        " WHERE ra.page_revision_id = ? AND ra.is_deleted = 0"));
    query.addBindValue(latest);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read the published files:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    QHash<QString, DocumentAttachmentVersion> byAttachment;
    while (query.next()) {
        DocumentAttachmentVersion version;
        version.attachmentId     = query.value(0).toString();
        version.id               = query.value(1).toString();
        version.sequence         = query.value(2).toInt();
        version.sizeBytes        = query.value(3).toLongLong();
        version.originalFileName = query.value(4).toString();
        byAttachment.insert(version.attachmentId, version);
    }

    for (DocumentAttachment& attachment : *attachments) {
        attachment.published = byAttachment.value(attachment.id);
    }
    return true;
}

bool DocumentAttachmentSets::wasEverPublished(const QString& attachmentId, bool* everPublished)
{
    m_errorString.clear();
    *everPublished = false;

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM document_page_revision_attachment ra"
        "  JOIN document_attachment_version v ON v.id = ra.attachment_version_id"
        " WHERE v.attachment_id = ? AND ra.is_deleted = 0"));
    query.addBindValue(attachmentId);

    if (!query.exec() || !query.next()) {
        m_errorString = QStringLiteral("Could not read the file's history:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    *everPublished = query.value(0).toInt() > 0;
    return true;
}

bool DocumentAttachmentSets::publishWith(const QString& pageId, const QString& pageRevisionId)
{
    m_errorString.clear();

    // The page's current set: every live file that is not on its way out,
    // each at its newest version. A file marked for removal is deliberately
    // not recorded — being left out of the new revision is what removing it
    // means (§1.2).
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "SELECT v.id FROM document_attachment a"
        "  JOIN document_attachment_version v ON v.attachment_id = a.id AND v.is_deleted = 0"
        " WHERE a.page_id = ? AND a.is_deleted = 0 AND a.remove_pending = 0"
        "   AND v.sequence = (SELECT MAX(sequence) FROM document_attachment_version"
        "                      WHERE attachment_id = a.id AND is_deleted = 0)"));
    query.addBindValue(pageId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read the page's files:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    QStringList versionIds;
    while (query.next()) {
        versionIds.append(query.value(0).toString());
    }

    const QString now = DocumentSql::nowUtc();
    for (const QString& versionId : versionIds) {
        QSqlQuery insert(m_database);
        insert.prepare(QStringLiteral(
            "INSERT INTO document_page_revision_attachment"
            " (id, page_revision_id, attachment_version_id,"
            "  created_at, created_by, updated_at, updated_by, is_deleted, origin_node,"
            "  revision)"
            " VALUES (?, ?, ?, ?, ?, ?, ?, 0, ?, 1)"));
        insert.addBindValue(QUuid::createUuid().toString(QUuid::WithoutBraces));
        insert.addBindValue(pageRevisionId);
        insert.addBindValue(versionId);
        insert.addBindValue(now);
        insert.addBindValue(DocumentSql::systemUser());
        insert.addBindValue(now);
        insert.addBindValue(DocumentSql::systemUser());
        insert.addBindValue(m_nodeId);

        if (!insert.exec()) {
            m_errorString = QStringLiteral("Could not record the revision's files:\n%1")
                                .arg(insert.lastError().text());
            return false;
        }
    }

    // Now the ones that were marked to go, go. The revision above is what
    // they leave behind: it does not list them, which is how "Rev 3 removed
    // this form" stays answerable from the sets themselves.
    QSqlQuery removals(m_database);
    removals.prepare(QStringLiteral("UPDATE document_attachment SET"
                                    "  is_deleted = 1, remove_pending = 0,"
                                    "  updated_at = ?, updated_by = ?, revision = revision + 1"
                                    " WHERE page_id = ? AND is_deleted = 0"
                                    "   AND remove_pending = 1"));
    removals.addBindValue(now);
    removals.addBindValue(DocumentSql::systemUser());
    removals.addBindValue(pageId);

    if (!removals.exec()) {
        m_errorString = QStringLiteral("Could not remove the files:\n%1")
                            .arg(removals.lastError().text());
        return false;
    }
    return true;
}

bool DocumentAttachmentSets::changesBetween(const QString& oldPageRevisionId,
                                            const QString& newPageRevisionId,
                                            QList<Change>* changes)
{
    m_errorString.clear();
    changes->clear();

    QList<PublishedAttachment> olds;
    QList<PublishedAttachment> news;
    if (!listForRevision(oldPageRevisionId, &olds)
        || !listForRevision(newPageRevisionId, &news)) {
        return false;
    }

    // By attachment, not by name: a file renamed between two revisions is
    // still the same file, and asking by id says so.
    QHash<QString, PublishedAttachment> before;
    for (const PublishedAttachment& published : olds) {
        before.insert(published.attachmentId, published);
    }

    for (const PublishedAttachment& published : news) {
        const PublishedAttachment was = before.take(published.attachmentId);
        if (was.sequence == published.sequence) {
            continue; // the same file, untouched
        }
        Change change;
        change.name         = published.name;
        change.fromSequence = was.sequence; // 0 when it was not there: added
        change.toSequence   = published.sequence;
        changes->append(change);
    }

    // Whatever is left was in the old revision and not in the new one.
    for (const PublishedAttachment& removed : before) {
        Change change;
        change.name         = removed.name;
        change.fromSequence = removed.sequence;
        change.toSequence   = 0;
        changes->append(change);
    }
    return true;
}

QString DocumentAttachmentSets::errorString() const
{
    return m_errorString;
}

QList<DocumentAttachmentSets::Change> DocumentAttachmentSets::changesInDraft(
    const QList<DocumentAttachment>& attachments)
{
    QList<Change> changes;
    for (const DocumentAttachment& attachment : attachments) {
        if (!attachment.isUnpublished()) {
            continue;
        }

        Change change;
        change.name = attachment.name;
        // 0 on either side means "not there": from 0 is added, to 0 is
        // removed, and the published sequence is what it is replacing.
        change.fromSequence = attachment.published.sequence;
        change.toSequence    = attachment.change() == DocumentAttachment::Change::Removed
                                   ? 0
                                   : attachment.latest.sequence;
        changes.append(change);
    }
    return changes;
}
