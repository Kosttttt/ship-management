#include "modules/documents/data/DocumentAttachmentRepository.h"

#include "core/TransactionScope.h"
#include "modules/documents/data/DocumentAttachmentSets.h"
#include "modules/documents/data/DocumentAttachmentVersions.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentSql.h"

#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

DocumentAttachmentRepository::DocumentAttachmentRepository(
    QSqlDatabase& database, DocumentPageRepository& pages, DocumentAttachmentSets& sets,
    DocumentAttachmentVersions& versions, const QString& nodeId)
    : m_database(database)
    , m_pages(pages)
    , m_sets(sets)
    , m_versions(versions)
    , m_nodeId(nodeId)
{
}

bool DocumentAttachmentRepository::listForPage(const QString&             pageId,
                                               QList<DocumentAttachment>* attachments)
{
    m_errorString.clear();
    attachments->clear();

    // Through the page repository, so a page in a space this installation
    // cannot see has no attachments here either — by id or any other route.
    std::optional<DocumentPage> page;
    if (!m_pages.findById(pageId, &page)) {
        m_errorString = m_pages.errorString();
        return false;
    }
    if (!page.has_value()) {
        return true; // not visible, or gone: no attachments, and not an error
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "SELECT id, page_id, name, description, remove_pending FROM document_attachment"
        " WHERE page_id = ? AND is_deleted = 0 ORDER BY name COLLATE NOCASE"));
    query.addBindValue(pageId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the attachments:\n%1").arg(query.lastError().text());
        return false;
    }

    while (query.next()) {
        DocumentAttachment attachment;
        attachment.id            = query.value(0).toString();
        attachment.pageId        = query.value(1).toString();
        attachment.name          = query.value(2).toString();
        attachment.description   = query.value(3).toString();
        attachment.removePending = query.value(4).toInt() != 0;
        attachments->append(attachment);
    }

    // The newest version of each, and the one the latest published revision
    // holds — which is what makes change() answerable without a stored flag.
    for (DocumentAttachment& attachment : *attachments) {
        QList<DocumentAttachmentVersion> versions;
        if (!m_versions.list(attachment.id, &versions)) {
            m_errorString = m_versions.errorString();
            return false;
        }
        if (!versions.isEmpty()) {
            attachment.latest = versions.first(); // newest first
        }
    }

    if (!m_sets.fillPublishedVersions(pageId, attachments)) {
        m_errorString = m_sets.errorString();
        return false;
    }
    return true;
}

bool DocumentAttachmentRepository::findById(const QString&                     attachmentId,
                                            std::optional<DocumentAttachment>* attachment)
{
    m_errorString.clear();
    attachment->reset();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "SELECT page_id FROM document_attachment WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(attachmentId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the attachment:\n%1").arg(query.lastError().text());
        return false;
    }
    if (!query.next()) {
        return true;
    }

    // Through the page's list, so visibility and the published version are
    // applied in exactly one place.
    QList<DocumentAttachment> attachments;
    if (!listForPage(query.value(0).toString(), &attachments)) {
        return false;
    }
    for (const DocumentAttachment& candidate : attachments) {
        if (candidate.id == attachmentId) {
            *attachment = candidate;
            break;
        }
    }
    return true;
}

bool DocumentAttachmentRepository::pageHasUnpublishedChanges(const QString& pageId,
                                                             bool*          changed)
{
    *changed = false;

    QList<DocumentAttachment> attachments;
    if (!listForPage(pageId, &attachments)) {
        return false;
    }
    for (const DocumentAttachment& attachment : attachments) {
        // The rule is in the domain (DocumentAttachment::change()), asked
        // here rather than written out a second time.
        if (attachment.isUnpublished()) {
            *changed = true;
            return true;
        }
    }
    return true;
}

bool DocumentAttachmentRepository::mayWrite(const QString& attachmentId, QString* why,
                                            QString* pageId)
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "SELECT page_id FROM document_attachment WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(attachmentId);

    if (!query.exec()) {
        *why = QStringLiteral("Could not read the attachment:\n%1").arg(query.lastError().text());
        return false;
    }
    if (!query.next()) {
        *why = QStringLiteral("That attachment is no longer there.");
        return false;
    }

    const QString owner = query.value(0).toString();
    if (pageId != nullptr) {
        *pageId = owner;
    }
    // §1.5: the page decides, and the page asks its space.
    return m_pages.mayWrite(owner, why);
}

bool DocumentAttachmentRepository::touch(const QString& attachmentId)
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE document_attachment SET"
                                 "  updated_at = ?, updated_by = ?, revision = revision + 1"
                                 " WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(DocumentSql::nowUtc());
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(attachmentId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not update the attachment:\n%1").arg(query.lastError().text());
        return false;
    }
    return true;
}

bool DocumentAttachmentRepository::add(const QString& pageId, const QString& fileName,
                                       const QString&    description,
                                       const QByteArray& data, const QString& mimeType,
                                       QString* newId)
{
    m_errorString.clear();

    if (!m_pages.mayWrite(pageId, &m_errorString)) { // §1.5, asked once
        return false;
    }

    // **Before anything is written** (§1.3). The rule and its wording live in
    // the domain, where they can be read and tested without a database.
    const QString refusal =
        DocumentAttachmentLimits::refusalFor(static_cast<qint64>(data.size()), fileName);
    if (!refusal.isEmpty()) {
        m_errorString = refusal;
        return false;
    }

    // The file row and its first version together or not at all: an
    // attachment with no versions would show in the list as a file that
    // cannot be opened.
    TransactionScope transaction(m_database);
    if (!transaction.isOpen()) {
        m_errorString = QStringLiteral("The file could not be attached: no transaction.");
        return false;
    }

    const QString id   = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString now  = DocumentSql::nowUtc();
    const QString name = QFileInfo(fileName).fileName();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "INSERT INTO document_attachment"
        " (id, page_id, name, description, remove_pending,"
        "  created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES (?, ?, ?, ?, 0, ?, ?, ?, ?, 0, ?, 1)"));
    query.addBindValue(id);
    query.addBindValue(pageId);
    // The file's own name is the display name: it is what the person who
    // attached it will look for, and §2.2 searches it.
    query.addBindValue(name);
    query.addBindValue(DocumentSql::nullableText(description.trimmed()));
    query.addBindValue(now);
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(now);
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(m_nodeId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not attach the file:\n%1").arg(query.lastError().text());
        return false;
    }

    if (!m_versions.insertNext(id, name, data, mimeType, QString(), nullptr)) {
        m_errorString = m_versions.errorString();
        return false;
    }

    if (!transaction.commit()) {
        m_errorString = QStringLiteral("Could not attach the file:\n%1")
                            .arg(m_database.lastError().text());
        return false;
    }

    if (newId != nullptr) {
        *newId = id;
    }
    return true;
}

bool DocumentAttachmentRepository::addVersionInTransaction(
    const QString& attachmentId, const QString& fileName, const QByteArray& data,
    const QString& mimeType, const QString& note, QString* newVersionId)
{
    m_errorString.clear();

    if (!mayWrite(attachmentId, &m_errorString)) {
        return false;
    }

    const QString refusal =
        DocumentAttachmentLimits::refusalFor(static_cast<qint64>(data.size()), fileName);
    if (!refusal.isEmpty()) {
        m_errorString = refusal;
        return false;
    }

    if (!m_versions.insertNext(attachmentId, fileName, data, mimeType, note, newVersionId)) {
        m_errorString = m_versions.errorString();
        return false;
    }
    return touch(attachmentId);
}

bool DocumentAttachmentRepository::addVersion(const QString& attachmentId,
                                              const QString& fileName, const QByteArray& data,
                                              const QString& mimeType, const QString& note,
                                              QString* newVersionId)
{
    m_errorString.clear();

    // The version row and the attachment's own updated_at together: a stored
    // file whose attachment still says it was last touched last month is a
    // small lie an audit trail does not need.
    TransactionScope transaction(m_database);
    if (!transaction.isOpen()) {
        m_errorString = QStringLiteral("The version could not be stored: no transaction.");
        return false;
    }
    if (!addVersionInTransaction(attachmentId, fileName, data, mimeType, note, newVersionId)) {
        return false;
    }
    if (!transaction.commit()) {
        m_errorString = QStringLiteral("The version could not be stored:\n%1")
                            .arg(m_database.lastError().text());
        return false;
    }
    return true;
}

QString DocumentAttachmentRepository::errorString() const
{
    return m_errorString;
}
