#include "modules/documents/service/DocumentPageStatus.h"

#include "modules/documents/data/DocumentDraftSnapshotRepository.h"

#include "modules/documents/data/DocumentAttachmentRepository.h"
#include "modules/documents/data/DocumentRevisionStore.h"

DocumentPageStatus::DocumentPageStatus(DocumentRevisionStore&           revisions,
                                       DocumentAttachmentRepository&    attachments,
                                       DocumentDraftSnapshotRepository& snapshots)
    : m_revisions(revisions)
    , m_attachments(attachments)
    , m_snapshots(snapshots)
{
}

bool DocumentPageStatus::hasUnpublishedChanges(const DocumentPage& page, bool* changed)
{
    m_errorString.clear();
    *changed = false;

    // The text, which is the half everything used to ask about.
    if (page.hasDraft()) {
        *changed = true;
        return true;
    }

    // And the files, which is the half nothing but the publisher asked about.
    if (!m_attachments.pageHasUnpublishedChanges(page.id, changed)) {
        m_errorString = m_attachments.errorString();
        return false;
    }
    return true;
}

bool DocumentPageStatus::stateFor(const DocumentPage& page, bool spaceIsManual,
                                  DocumentPageState* state)
{
    m_errorString.clear();

    // Which revision is in force, and the manual's number for it — a rule,
    // and the revision store's to answer (§4.2).
    if (!m_revisions.stateFor(page, spaceIsManual, state)) {
        m_errorString = m_revisions.errorString();
        return false;
    }
    // §1 of the polish round: whether History has an earlier draft to
    // offer. A read that fails is read as "none" rather than failing the
    // whole state — a page that will not draw because its snapshots could
    // not be counted would be a worse answer than a greyed menu item.
    QList<DocumentDraftSnapshot> earlier;
    state->hasEarlierDrafts =
        m_snapshots.listFor(page.id, &earlier) && !earlier.isEmpty();

    return hasUnpublishedChanges(page, &state->unpublishedChanges);
}

QString DocumentPageStatus::errorString() const
{
    return m_errorString;
}
