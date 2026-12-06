#include "modules/documents/service/DocumentFilePublisher.h"

#include "core/TransactionScope.h"
#include "modules/documents/data/DocumentFileVersions.h"
#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/domain/DocumentAttachment.h"

#include <QFileInfo>

#include <optional>

DocumentFilePublisher::DocumentFilePublisher(QSqlDatabase&            database,
                                             DocumentSpaceRepository& documents,
                                             DocumentFileVersions&    versions,
                                             DocumentRevisionStore&   revisions)
    : m_database(database)
    , m_documents(documents)
    , m_versions(versions)
    , m_revisions(revisions)
{
}

bool DocumentFilePublisher::versionsOf(const QString&              documentId,
                                       QList<DocumentFileVersion>* versions)
{
    m_errorString.clear();

    // Through the document repository first, so a version list cannot be got
    // for a library this installation may not see (§4) — findById() applies
    // the visibility rule, and an id from a stale menu is exactly the way
    // somebody would get round it.
    std::optional<DocumentSpace> document;
    if (!m_documents.findById(documentId, &document)) {
        m_errorString = m_documents.errorString();
        return false;
    }
    if (!document.has_value()) {
        m_errorString = QStringLiteral("This document is no longer there.");
        return false;
    }

    if (!m_versions.list(documentId, versions)) {
        m_errorString = m_versions.errorString();
        return false;
    }
    return true;
}

bool DocumentFilePublisher::stateOf(const QString& documentId, DocumentFileState* state)
{
    *state = DocumentFileState();

    QList<DocumentFileVersion> versions;
    if (!versionsOf(documentId, &versions)) {
        return false;
    }

    // Newest first from the store. The current version is the newest one a
    // revision names; everything newer than it is pending.
    //
    // Read this way round rather than "the highest published number", because
    // what makes a version current is that a revision names it — so the two
    // can never disagree about which file is in force (CLAUDE.md §6.7).
    for (const DocumentFileVersion& version : versions) {
        if (version.isPublished()) {
            if (!state->current.has_value()) {
                state->current = version;
            }
            continue;
        }
        if (!state->current.has_value()) {
            state->pending.prepend(version); // oldest first, so last() is newest
        }
    }
    return true;
}

bool DocumentFilePublisher::hasUnpublishedChanges(const QString& documentId, bool* changed)
{
    *changed = false;

    DocumentFileState state;
    if (!stateOf(documentId, &state)) {
        return false;
    }
    *changed = state.hasUnpublishedChanges();
    return true;
}

bool DocumentFilePublisher::findEditableFile(const QString& documentId)
{
    m_errorString.clear();

    std::optional<DocumentSpace> document;
    if (!m_documents.findById(documentId, &document)) {
        m_errorString = m_documents.errorString();
        return false;
    }
    if (!document.has_value()) {
        m_errorString = QStringLiteral("This document is no longer there.");
        return false;
    }
    if (!document->isFile()) {
        // Not a message a person should ever see: the screen only offers
        // Upload and Publish on a File document. It is here because a service
        // that trusted its caller about what kind of document this is would
        // write a file version against a manual.
        m_errorString = QStringLiteral("This is not a file document.");
        return false;
    }
    if (!m_documents.mayEdit(*document)) {
        m_errorString = QStringLiteral(
            "This document is managed elsewhere and cannot be changed on this computer.");
        return false;
    }
    return true;
}

bool DocumentFilePublisher::upload(const QString& documentId, const QString& fileName,
                                   const QByteArray& data, const QString& mimeType,
                                   const QString& label, const QString& note,
                                   QString* newVersionId)
{
    if (!findEditableFile(documentId)) {
        return false;
    }

    // **Before anything is written** (§2), and the same 25 MB rule as an
    // attachment — the same function, not a second copy of the number.
    const QString refusal = DocumentAttachmentLimits::refusalFor(
        static_cast<qint64>(data.size()), QFileInfo(fileName).fileName());
    if (!refusal.isEmpty()) {
        m_errorString = refusal;
        return false;
    }

    if (!m_versions.insertNext(documentId, QFileInfo(fileName).fileName(), data, mimeType,
                               label, note, newVersionId)) {
        m_errorString = m_versions.errorString();
        return false;
    }
    return true;
}

bool DocumentFilePublisher::publish(const QString& documentId, const QString& note,
                                    const DocumentRevisionControl& control,
                                    int* publishedNumber)
{
    // §3.2's revision line, refused in the service exactly as for a page and
    // a manual (§8). A drawing is a controlled document too.
    m_errorString = revisionControlRefusal(control);
    if (!m_errorString.isEmpty()) {
        return false;
    }

    if (!findEditableFile(documentId)) {
        return false;
    }

    DocumentFileState state;
    if (!stateOf(documentId, &state)) {
        return false;
    }
    if (state.pending.isEmpty()) {
        m_errorString = QStringLiteral(
            "There is nothing to publish: no new version of this file has been uploaded.");
        return false;
    }

    // The newest pending version. Uploading twice before publishing is
    // allowed — somebody may replace a file they had just put up — and what
    // gets published is the one they ended with. The earlier ones stay in the
    // list, unpublished, as the record of what was tried.
    const DocumentFileVersion toPublish = state.pending.last();

    // The version and its revision number have to land together: a revision
    // naming a version that is not there, or a version nothing names, would
    // both be a File document with no current file.
    TransactionScope transaction(m_database);
    if (!transaction.isOpen()) {
        m_errorString = QStringLiteral("Could not start writing to the database.");
        return false;
    }

    int number = 0;
    if (!m_revisions.nextSpaceNumber(documentId, &number)) {
        m_errorString = m_revisions.errorString();
        return false;
    }

    QString revisionId;
    if (!m_revisions.insertSpaceRevision(documentId, number, note, control, &revisionId,
                                         toPublish.id)) {
        m_errorString = m_revisions.errorString();
        return false;
    }

    if (!transaction.commit()) {
        m_errorString = QStringLiteral("Could not save the revision.");
        return false;
    }

    if (publishedNumber != nullptr) {
        *publishedNumber = number;
    }
    return true;
}

QString DocumentFilePublisher::errorString() const
{
    return m_errorString;
}
