#pragma once

#include "modules/documents/domain/DocumentPage.h"

#include <QString>

class DocumentAttachmentRepository;
class DocumentDraftSnapshotRepository;
class DocumentRevisionStore;

// **"Does this page have unpublished changes?" — asked here and nowhere
// else** (documents-layout-spec.md §1.3).
//
// It exists because that question had four different answers. The publisher
// counted a text draft *or* a pending attachment change; the
// unpublished-changes bar, the marker in the tree, a Collection page's
// Publish button and Compare with published each asked `page.hasDraft()`,
// which is the text alone. So a page whose only change was an attached form
// showed no bar and no marker, could not be published in a Collection space,
// and its Compare button did nothing — while the Publish revision… list,
// which asked the other way, listed it correctly. Four copies of one question
// is how four answers happen, so now there is one.
//
// In the service layer because it spans three repositories — the page's
// draft, its attachments and its earlier drafts — and none owns the others
// (CLAUDE.md §4).
class DocumentPageStatus
{
public:
    DocumentPageStatus(DocumentRevisionStore&           revisions,
                       DocumentAttachmentRepository&    attachments,
                       DocumentDraftSnapshotRepository& snapshots);

    // A text draft, **or** any pending attachment change: a file added, a new
    // version uploaded, or one marked to be removed
    // (document-attachments-search-spec.md §1.2).
    bool hasUnpublishedChanges(const DocumentPage& page, bool* changed);

    // Everything the page view needs about one page, including that answer.
    //
    // The state is assembled here rather than by the screen so that nobody
    // can build a half-filled one: a DocumentPageState whose
    // `unpublishedChanges` was never worked out would look exactly like a
    // page with nothing outstanding, which is the bug this class exists for.
    bool stateFor(const DocumentPage& page, bool spaceIsManual, DocumentPageState* state);

    QString errorString() const;

private:
    DocumentRevisionStore&           m_revisions;
    DocumentAttachmentRepository&    m_attachments;
    DocumentDraftSnapshotRepository& m_snapshots;
    QString                       m_errorString;
};
