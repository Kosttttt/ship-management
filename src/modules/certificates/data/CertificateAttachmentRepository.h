#pragma once

#include "core/InstallationContext.h"
#include "modules/certificates/domain/CertificateAttachment.h"

#include <QHash>
#include <QString>

#include <optional>

class QSqlDatabase;

// Reads and writes certificate attachments (certificate-attachment-spec §7).
//
// SQL only. This class never touches the filesystem — moving and copying the
// actual files is CertificateAttachmentStorage's job, and keeping the two apart
// is what makes each of them testable on its own.
//
// Mirrors CertificateExtensionRepository, including its one structural quirk:
// an attachment has no vessel_id of its own, so the VESSEL-mode scope filter is
// applied transitively, through the certificate the attachment belongs to.
class CertificateAttachmentRepository
{
public:
    CertificateAttachmentRepository(QSqlDatabase&              database,
                                    const InstallationContext& installation);

    // The one active (not-yet-replaced) attachment for a certificate, if any.
    // Another vessel's certificate returns nothing rather than an error — the
    // established "not found is a successful answer" precedent, which also
    // keeps this safe to call per row from a list reload.
    bool findActiveFor(const QString&                        certificateId,
                       std::optional<CertificateAttachment>* attachment);

    // Every active attachment on one vessel, keyed by certificate id, in a
    // single query (certificate-updates-spec.md §2).
    //
    // The list screen asked findActiveFor() once per row, which is the N+1
    // the earlier specs knowingly accepted at this fleet's sizes. §2 asks for
    // it to stop: the list now needs each row's attach date as well as
    // whether it has a document at all, and the Document filter needs both
    // before it can decide which rows to keep — so the same question would
    // otherwise be asked three times per certificate.
    //
    // A missing key means "no document", which is the ordinary case and not
    // an error. Scope is applied through the certificate, exactly as
    // findActiveFor() does.
    bool listActiveForVessel(const QString&                          vesselId,
                             QHash<QString, CertificateAttachment>* byCertificateId);

    // Soft-deletes whatever is currently active for this certificate, if any,
    // and inserts a new row for relativePath — one call rather than the
    // separate start()/resolve() an extension needs, because "replace" is the
    // only thing anything ever asks for here (§7).
    //
    // relativePath must already be relative to the managed data folder: it is
    // the path CertificateAttachmentStorage reports having actually used, and
    // storing an absolute one would break CLAUDE.md §6.9.
    bool attach(const QString& certificateId, const QString& relativePath,
                QString* newId = nullptr);

    // Soft-deletes whatever is currently active for this certificate without
    // putting anything in its place
    // (certificate-attachment-addendum-2-spec §5).
    //
    // The other half of attach(), and separate from it because the two mean
    // different things: attach() records a supersession, this records that
    // there is no document after all. Affecting zero rows is success — nothing
    // attached is a normal case, and the menu entry that leads here is only
    // offered when there is something, so reaching it with nothing is a race
    // rather than an error.
    bool detach(const QString& certificateId);

    QString errorString() const;

private:
    // The parent's vessel id, with scope applied. Sets *ok to false and fills
    // m_errorString when the certificate is missing or out of scope.
    QString vesselIdForCertificate(const QString& certificateId, bool* ok);

    bool isScopedToOneVessel() const;

    QSqlDatabase&       m_database;
    // By value, never by reference — see InstallationContext.h.
    InstallationContext m_installation;
    QString             m_errorString;
};
