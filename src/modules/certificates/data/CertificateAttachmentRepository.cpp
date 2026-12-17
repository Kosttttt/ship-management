#include "modules/certificates/data/CertificateAttachmentRepository.h"

#include "core/InstallationContext.h"

#include <QDateTime>
#include <QDir>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTimeZone>
#include <QUuid>

namespace {

const QString kSystemUser = QStringLiteral("SYSTEM");

QString nowUtc()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate); // CLAUDE.md §6.2
}

CertificateAttachment attachmentFromRow(const QSqlQuery& query)
{
    CertificateAttachment attachment;
    attachment.id            = query.value(0).toString();
    attachment.certificateId = query.value(1).toString();
    attachment.relativePath  = query.value(2).toString();
    // §5: stored as ISO-8601 UTC, and said again on the way back — the same
    // way DocumentDraftSnapshotRepository does it. Without it the value reads
    // as local time, and the conversion for display becomes a no-op that can
    // be wrong by a day either side of midnight.
    attachment.createdAt = QDateTime::fromString(query.value(3).toString(), Qt::ISODate);
    attachment.createdAt.setTimeZone(QTimeZone::UTC);
    return attachment;
}

// The columns attachmentFromRow() reads, in its order. One string, so the
// two queries that build an attachment cannot select them differently.
const char* const kAttachmentColumns =
    "a.id, a.certificate_id, a.relative_path, a.created_at";

// The SELECT both reads run: they differ only in which column narrows them
// and in how the rows come back. Sharing it is not tidiness — an attachment
// has no vessel of its own, so the scope filter can only be applied through
// this join, and a filter present in one read and missing from the other is
// exactly the leak CLAUDE.md §3 exists to prevent.
QString activeAttachmentSql(const char* filterColumn, bool scoped, const char* tail)
{
    QString sql = QStringLiteral("SELECT %1"
                                 "  FROM certificate_attachment a"
                                 "  JOIN certificate c ON c.id = a.certificate_id"
                                 " WHERE %2 = ? AND a.is_deleted = 0 AND c.is_deleted = 0")
                      .arg(QLatin1String(kAttachmentColumns), QLatin1String(filterColumn));
    if (scoped) {
        sql += QStringLiteral(" AND c.vessel_id = ?");
    }
    return sql + QLatin1String(tail);
}

} // namespace

CertificateAttachmentRepository::CertificateAttachmentRepository(
    QSqlDatabase& database, const InstallationContext& installation)
    : m_database(database)
    , m_installation(installation)
{
}

bool CertificateAttachmentRepository::isScopedToOneVessel() const
{
    return m_installation.isConfigured() && m_installation.mode() == InstallationMode::Vessel;
}

bool CertificateAttachmentRepository::findActiveFor(
    const QString& certificateId, std::optional<CertificateAttachment>* attachment)
{
    m_errorString.clear();
    attachment->reset();

    if (certificateId.isEmpty()) {
        return true; // nothing asked for, nothing found — not an error
    }

    const bool scoped = isScopedToOneVessel();

    QSqlQuery query(m_database);
    // Newest first with a limit: at most one attachment is active at a time,
    // enforced by attach(), but a row that somehow slipped past that — a
    // future sync merging two sides, say — then resolves to the latest rather
    // than to whichever the database happened to return first.
    query.prepare(activeAttachmentSql("a.certificate_id", scoped,
                                      " ORDER BY a.created_at DESC LIMIT 1"));
    query.addBindValue(certificateId);
    if (scoped) {
        query.addBindValue(m_installation.vesselScope());
    }

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read the certificate's attachment:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    if (query.next()) {
        *attachment = attachmentFromRow(query);
    }
    return true;
}

bool CertificateAttachmentRepository::listActiveForVessel(
    const QString& vesselId, QHash<QString, CertificateAttachment>* byCertificateId)
{
    m_errorString.clear();
    byCertificateId->clear();

    if (vesselId.isEmpty()) {
        return true; // no vessel on screen, nothing to read — not an error
    }

    const bool scoped = isScopedToOneVessel();

    QSqlQuery query(m_database);
    // Oldest first, with no limit: if two rows for one certificate ever
    // coexist, the newest is the one left in the hash, which is the same
    // answer findActiveFor() above gives to the same hypothetical.
    query.prepare(activeAttachmentSql("c.vessel_id", scoped, " ORDER BY a.created_at ASC"));
    query.addBindValue(vesselId);
    if (scoped) {
        query.addBindValue(m_installation.vesselScope());
    }

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read the vessel's attachments:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    while (query.next()) {
        const CertificateAttachment attachment = attachmentFromRow(query);
        byCertificateId->insert(attachment.certificateId, attachment);
    }
    return true;
}

QString CertificateAttachmentRepository::vesselIdForCertificate(const QString& certificateId,
                                                                bool*          ok)
{
    *ok = false;

    if (certificateId.isEmpty()) {
        m_errorString = QStringLiteral("An attachment must belong to a certificate.");
        return QString();
    }

    QSqlQuery query(m_database);
    query.prepare(
        QStringLiteral("SELECT vessel_id FROM certificate WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(certificateId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the certificate:\n%1").arg(query.lastError().text());
        return QString();
    }

    if (!query.next()) {
        m_errorString = QStringLiteral("That certificate no longer exists, so a document cannot "
                                       "be attached to it.");
        return QString();
    }

    const QString vesselId = query.value(0).toString();

    if (isScopedToOneVessel() && vesselId != m_installation.vesselScope()) {
        m_errorString =
            QStringLiteral("This installation may only manage its own vessel's certificates.");
        return QString();
    }

    *ok = true;
    return vesselId;
}

bool CertificateAttachmentRepository::attach(const QString& certificateId,
                                             const QString& relativePath,
                                             QString*       newId)
{
    m_errorString.clear();

    bool ok = false;
    vesselIdForCertificate(certificateId, &ok);
    if (!ok) {
        return false;
    }

    if (relativePath.isEmpty()) {
        m_errorString = QStringLiteral("An attachment needs the path of the stored file.");
        return false;
    }

    // A path that is absolute on this machine would be wrong on the other side
    // of a sync (CLAUDE.md §6.9). Refused here rather than quietly stored,
    // because by the time anyone noticed, the folder would already have been
    // copied to another machine.
    if (QDir::isAbsolutePath(relativePath)) {
        m_errorString = QStringLiteral("An attachment path must be relative to the managed data "
                                       "folder, not absolute.");
        return false;
    }

    const QString id  = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString now = nowUtc();

    // Both statements or neither: a soft delete without the replacement row
    // would leave the certificate looking as though it had never had a
    // document, while its file sat in the archive.
    if (!m_database.transaction()) {
        m_errorString = QStringLiteral("Could not start a transaction:\n%1")
                            .arg(m_database.lastError().text());
        return false;
    }

    // Soft delete, never a hard DELETE (CLAUDE.md §6.4). The replaced row is
    // what records that the archived file on disk was once the real document;
    // §10 defers a screen for browsing them precisely because it survives.
    QSqlQuery retire(m_database);
    retire.prepare(QStringLiteral(
        "UPDATE certificate_attachment SET"
        "  is_deleted = 1, updated_at = ?, updated_by = ?, revision = revision + 1"
        " WHERE certificate_id = ? AND is_deleted = 0"));
    retire.addBindValue(now);
    retire.addBindValue(kSystemUser);
    retire.addBindValue(certificateId);

    if (!retire.exec()) {
        m_errorString = QStringLiteral("Could not replace the previous attachment:\n%1")
                            .arg(retire.lastError().text());
        m_database.rollback();
        return false;
    }

    QSqlQuery insert(m_database);
    insert.prepare(QStringLiteral(
        "INSERT INTO certificate_attachment"
        " (id, certificate_id, relative_path,"
        "  created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES (?, ?, ?, ?, ?, ?, ?, 0, ?, 1)"));
    insert.addBindValue(id);
    insert.addBindValue(certificateId);
    insert.addBindValue(relativePath);
    insert.addBindValue(now);
    insert.addBindValue(kSystemUser);
    insert.addBindValue(now);
    insert.addBindValue(kSystemUser);
    insert.addBindValue(m_installation.nodeId());

    if (!insert.exec()) {
        m_errorString =
            QStringLiteral("Could not save the attachment:\n%1").arg(insert.lastError().text());
        m_database.rollback();
        return false;
    }

    if (!m_database.commit()) {
        m_errorString =
            QStringLiteral("Could not save the attachment:\n%1").arg(m_database.lastError().text());
        m_database.rollback();
        return false;
    }

    if (newId != nullptr) {
        *newId = id;
    }
    return true;
}

bool CertificateAttachmentRepository::detach(const QString& certificateId)
{
    m_errorString.clear();

    // Scope is checked even though this only ever narrows an UPDATE: another
    // vessel's certificate must be refused with a message, not silently affect
    // zero rows and then report success — the same call resolve() makes for an
    // extension.
    bool ok = false;
    vesselIdForCertificate(certificateId, &ok);
    if (!ok) {
        return false;
    }

    // Soft delete, never a hard DELETE (CLAUDE.md §6.4), even though the file
    // itself really is deleted afterwards. The row has to replicate the
    // deletion to the other side, and the audit trail has to survive it; what
    // §5 refuses to keep is the *document*, not the record that there was one.
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "UPDATE certificate_attachment SET"
        "  is_deleted = 1, updated_at = ?, updated_by = ?, revision = revision + 1"
        " WHERE certificate_id = ? AND is_deleted = 0"));
    query.addBindValue(nowUtc());
    query.addBindValue(kSystemUser);
    query.addBindValue(certificateId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not remove the attached document:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    return true; // affecting zero rows (nothing attached) is not a failure
}

QString CertificateAttachmentRepository::errorString() const
{
    return m_errorString;
}
