#include "modules/documents/service/DocumentDraftSnapshots.h"

#include "modules/documents/data/DocumentDraftSnapshotRepository.h"
#include "modules/documents/data/DocumentPageRepository.h"

DocumentDraftSnapshots::DocumentDraftSnapshots(DocumentPageRepository&          pages,
                                               DocumentDraftSnapshotRepository& snapshots)
    : m_pages(pages)
    , m_snapshots(snapshots)
{
}

void DocumentDraftSnapshots::startSession(const QString& pageId)
{
    m_keptThisSession.remove(pageId);
}

void DocumentDraftSnapshots::endSession(const QString& pageId)
{
    m_keptThisSession.remove(pageId);
}

bool DocumentDraftSnapshots::beforeSave(const QString& pageId)
{
    if (pageId.isEmpty() || m_keptThisSession.contains(pageId)) {
        return true;
    }

    // Marked before the write, not after: a session keeps at most one
    // "before editing" copy even if the write fails and autosave retries it
    // ten seconds later. The text it would keep the second time is the same
    // stored draft anyway.
    m_keptThisSession.insert(pageId);
    return keepStoredDraft(pageId, DraftSnapshotReason::BeforeEditing);
}

bool DocumentDraftSnapshots::take(const QString& pageId, DraftSnapshotReason reason)
{
    if (pageId.isEmpty()) {
        return true;
    }
    return keepStoredDraft(pageId, reason);
}

bool DocumentDraftSnapshots::keepStoredDraft(const QString&      pageId,
                                             DraftSnapshotReason reason)
{
    std::optional<DocumentPage> page;
    if (!m_pages.findById(pageId, &page)) {
        m_errorString = m_pages.errorString();
        return false;
    }
    if (!page.has_value()) {
        // The page is gone, or belongs to a space this installation cannot
        // see. Nothing to keep, and not an error here: the caller's own write
        // will fail with the proper message.
        return true;
    }

    // **Nothing to keep means no text.** A snapshot exists to give writing
    // back, and a copy of nothing is not something anybody would restore.
    //
    // The case this really catches is the common one: a section arrives
    // with a title and an empty body, so the first save of the first
    // session would otherwise file "General" with nothing in it and the
    // reader would find an "Earlier draft" offering them a blank page.
    // Going back to a blank section is what Discard draft is for.
    //
    // The title is deliberately not enough on its own, for the same reason.
    if (page->draftContent.isEmpty()) {
        return true;
    }

    bool                  found = false;
    DocumentDraftSnapshot newest;
    if (!m_snapshots.newestFor(pageId, &found, &newest)) {
        m_errorString = m_snapshots.errorString();
        return false;
    }

    // Identical to the one already kept. This happens in ordinary use: open
    // a page, type, leave, come straight back and type again — the second
    // session's "before editing" copy would be the first session's saved
    // text, which is already the newest snapshot.
    if (found && newest.title == page->draftTitle && newest.content == page->draftContent) {
        return true;
    }

    if (!m_snapshots.insert(pageId, page->draftTitle, page->draftContent, reason)) {
        m_errorString = m_snapshots.errorString();
        return false;
    }
    return true;
}

bool DocumentDraftSnapshots::listFor(const QString&                pageId,
                                     QList<DocumentDraftSnapshot>* snapshots)
{
    if (!m_snapshots.listFor(pageId, snapshots)) {
        m_errorString = m_snapshots.errorString();
        return false;
    }
    return true;
}

QString DocumentDraftSnapshots::errorString() const
{
    return m_errorString;
}
