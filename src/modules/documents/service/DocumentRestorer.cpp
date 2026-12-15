#include "modules/documents/service/DocumentRestorer.h"

#include "core/TransactionScope.h"
#include "modules/documents/data/DocumentAttachmentRemovals.h"
#include "modules/documents/data/DocumentAttachmentRepository.h"
#include "modules/documents/data/DocumentAttachmentSets.h"
#include "modules/documents/data/DocumentAttachmentVersions.h"
#include "modules/documents/data/DocumentHistoryReader.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/service/DocumentDraftSnapshots.h"

#include <QHash>

#include <optional>

DocumentRestorer::DocumentRestorer(QSqlDatabase& database, DocumentPageRepository& pages,
                                   DocumentHistoryReader&        history,
                                   DocumentAttachmentRepository& attachments,
                                   DocumentAttachmentRemovals&   removals,
                                   DocumentAttachmentSets&       sets,
                                   DocumentAttachmentVersions&   versions,
                                   DocumentDraftSnapshots&       snapshots)
    : m_database(database)
    , m_pages(pages)
    , m_history(history)
    , m_attachments(attachments)
    , m_removals(removals)
    , m_sets(sets)
    , m_versions(versions)
    , m_snapshots(snapshots)
{
}

bool DocumentRestorer::restoreIntoDraft(const QString& pageRevisionId)
{
    m_errorString.clear();

    std::optional<DocumentPageRevision> revision;
    if (!m_history.findPageRevision(pageRevisionId, &revision)) {
        m_errorString = m_history.errorString();
        return false;
    }
    if (!revision.has_value()) {
        m_errorString = QStringLiteral("That revision is no longer there.");
        return false;
    }

    // The page itself must still be in the tree, and this is asked first
    // because it is the case with something to explain: a page withdrawn
    // from a manual is deliberately not restorable in this step (§6). Its
    // history stays readable through the Record of Revisions, and bringing a
    // withdrawn section back is a decision with its own consequences for the
    // manual's next revision, so it waits for a step that can state them.
    //
    // Asking before the write rule leaks nothing: findById() already applies
    // §4.3's visibility, so a page in a space this installation cannot see
    // gives the same answer as a page that is not there — which is the only
    // thing anybody here is entitled to know about it.
    std::optional<DocumentPage> page;
    if (!m_pages.findById(revision->pageId, &page)) {
        m_errorString = m_pages.errorString();
        return false;
    }
    if (!page.has_value()) {
        m_errorString = QStringLiteral(
            "That page is no longer in the tree, so there is nothing to restore it into.");
        return false;
    }

    // §4.3's write rule, asked of the repository that owns it. A vessel may
    // read a company manual's history and compare its revisions; it may not
    // restore one.
    if (!m_pages.mayWrite(page->id, &m_errorString)) {
        return false;
    }

    // The text and the files together or not at all: a draft holding one
    // revision's words and another's forms is not a revision of anything.
    TransactionScope transaction(m_database);
    if (!transaction.isOpen()) {
        m_errorString = QStringLiteral("The revision could not be restored: no transaction.");
        return false;
    }

    // §1: what the draft says now, before it is replaced. Inside the
    // transaction, so a restore that fails halfway leaves neither the copy
    // nor the new draft.
    if (!m_snapshots.take(page->id, DraftSnapshotReason::BeforeRestoring)) {
        m_errorString = m_snapshots.errorString();
        return false;
    }

    // The draft, and only the draft. Nothing here writes a revision.
    if (!m_pages.saveDraft(page->id, revision->title, revision->content)) {
        m_errorString = m_pages.errorString();
        return false;
    }
    if (!restoreAttachments(page->id, pageRevisionId)) {
        return false;
    }

    if (!transaction.commit()) {
        m_errorString = QStringLiteral("The revision could not be restored.");
        return false;
    }
    return true;
}

bool DocumentRestorer::restoreAttachments(const QString& pageId, const QString& pageRevisionId)
{
    QList<DocumentAttachmentSets::PublishedAttachment> wanted;
    if (!m_sets.listForRevision(pageRevisionId, &wanted)) {
        m_errorString = m_sets.errorString();
        return false;
    }

    QList<DocumentAttachment> current;
    if (!m_attachments.listForPage(pageId, &current)) {
        m_errorString = m_attachments.errorString();
        return false;
    }

    QHash<QString, DocumentAttachment> byId;
    for (const DocumentAttachment& attachment : current) {
        byId.insert(attachment.id, attachment);
    }

    for (const DocumentAttachmentSets::PublishedAttachment& file : wanted) {
        const DocumentAttachment present = byId.take(file.attachmentId);
        if (present.id.isEmpty()) {
            // The file was taken out of the page by a later revision, so its
            // row is gone. Bringing it back is deliberately **not** part of
            // this step: restoring a removed form is the same question as
            // restoring a withdrawn page, which document-history-spec.md §6
            // left for later, and doing half of it quietly would be worse
            // than leaving it out loudly.
            continue;
        }

        // On its way out in the draft, and this revision had it: it stays.
        if (present.removePending && !m_removals.setRemovePending(present.id, false)) {
            m_errorString = m_removals.errorString();
            return false;
        }

        if (present.latest.id == file.versionId) {
            continue; // already the version this revision was published with
        }

        // A version is immutable, so making an old one current means adding
        // a copy of it as the newest — exactly as restoring text makes a copy
        // of old content the current draft.
        QByteArray data;
        if (!m_versions.data(file.versionId, &data)) {
            m_errorString = m_versions.errorString();
            return false;
        }

        std::optional<DocumentAttachmentVersion> source;
        if (!m_versions.find(file.versionId, &source) || !source.has_value()) {
            m_errorString = QStringLiteral("That version of '%1' is no longer there.")
                                .arg(file.name);
            return false;
        }

        if (!m_attachments.addVersionInTransaction(
                present.id, source->originalFileName, data, source->mimeType,
                QStringLiteral("Restored v%1").arg(file.sequence), nullptr)) {
            m_errorString = m_attachments.errorString();
            return false;
        }
    }

    // Whatever is left is on the page now and was not in that revision, so
    // the draft marks it to go — which is undoable until it is published,
    // like every other removal (§1.2).
    for (const DocumentAttachment& extra : byId) {
        if (extra.removePending) {
            continue;
        }
        if (!m_removals.setRemovePending(extra.id, true)) {
            m_errorString = m_removals.errorString();
            return false;
        }
    }
    return true;
}

QString DocumentRestorer::errorString() const
{
    return m_errorString;
}
