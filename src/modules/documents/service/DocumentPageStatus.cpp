#include "modules/documents/service/DocumentPageStatus.h"

#include "modules/documents/data/DocumentAttachmentRepository.h"
#include "modules/documents/data/DocumentRevisionStore.h"

DocumentPageStatus::DocumentPageStatus(DocumentRevisionStore&        revisions,
                                       DocumentAttachmentRepository& attachments)
    : m_revisions(revisions)
    , m_attachments(attachments)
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
    return hasUnpublishedChanges(page, &state->unpublishedChanges);
}

QString DocumentPageStatus::errorString() const
{
    return m_errorString;
}
