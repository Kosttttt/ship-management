#include "modules/documents/service/DocumentRevisionWriter.h"

#include "modules/documents/data/DocumentAttachmentSets.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/data/DocumentSearchIndex.h"

#include <optional>

DocumentRevisionWriter::DocumentRevisionWriter(DocumentPageRepository& pages,
                                               DocumentRevisionStore&  revisions,
                                               DocumentSearchIndex&    search,
                                               DocumentAttachmentSets& attachments)
    : m_pages(pages)
    , m_revisions(revisions)
    , m_search(search)
    , m_attachments(attachments)
{
}

bool DocumentRevisionWriter::write(const DocumentPage& page, const QString& spaceRevisionId,
                                   bool                           withdrawing,
                                   const DocumentRevisionControl& control,
                                   const QString& note, QString* newRevisionId)
{
    m_errorString.clear();

    std::optional<DocumentPageRevision> published;
    if (!m_revisions.latestPageRevision(page.id, &published)) {
        m_errorString = m_revisions.errorString();
        return false;
    }

    int number = 0;
    if (!m_revisions.nextPageNumber(page.id, &number)) {
        m_errorString = m_revisions.errorString();
        return false;
    }

    // A withdrawal records what was in force when it went, rather than
    // nothing: the revision that removes a section should still say what the
    // section said. A page published because one of its files changed keeps
    // its text for the opposite reason — nobody edited it.
    const bool keepsPublishedText = (withdrawing || !page.hasDraft()) && published.has_value();
    const QString title   = keepsPublishedText ? published->title : page.draftTitle;
    const QString content = keepsPublishedText ? published->content : page.draftContent;

    QString revisionId;
    if (!m_revisions.insertPageRevision(page.id, number, spaceRevisionId, title, content, note,
                                        control, &revisionId)) {
        m_errorString = m_revisions.errorString();
        return false;
    }

    // The plain text and the index row, next to the revision that owns them
    // (§2.3). An immutable row, so neither can ever go stale.
    if (!m_search.indexRevision(revisionId, page.id, content)) {
        m_errorString = m_search.errorString();
        return false;
    }

    // Which files this revision is issued with (§1.2). A withdrawn page's
    // revision records none: it is leaving the manual, and the files leave
    // with it.
    if (!withdrawing && !m_attachments.publishWith(page.id, revisionId)) {
        m_errorString = m_attachments.errorString();
        return false;
    }

    if (!m_pages.clearDraft(page.id)) {
        m_errorString = m_pages.errorString();
        return false;
    }

    if (newRevisionId != nullptr) {
        *newRevisionId = revisionId;
    }
    return true;
}

QString DocumentRevisionWriter::errorString() const
{
    return m_errorString;
}
