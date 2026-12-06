#pragma once

#include "modules/documents/domain/DocumentControl.h"
#include "modules/documents/domain/DocumentPage.h"

#include <QString>

class DocumentAttachmentSets;
class DocumentPageRepository;
class DocumentRevisionStore;
class DocumentSearchIndex;

// Publishing **one page** as one revision — the step both kinds of publishing
// are built out of (document-management-spec.md §6.2,
// document-attachments-search-spec.md §1.2, §2.3).
//
// A Collection page publishes one of these on its own; a Manual revision
// publishes one for each page it covers. Step 3 gave that step three more
// things to do — the plain text for search, the index row, and the attachment
// set the revision is issued with — and doing them in two places is how two
// places start to differ. So it is one place.
//
// Everything here runs inside the caller's transaction and opens none of its
// own: a revision, its index row, its files and the cleared draft land
// together or not at all.
class DocumentRevisionWriter
{
public:
    DocumentRevisionWriter(DocumentPageRepository& pages, DocumentRevisionStore& revisions,
                           DocumentSearchIndex& search, DocumentAttachmentSets& attachments);

    // Writes the next revision of `page`.
    //
    // `spaceRevisionId` is the manual revision it belongs to, or empty in a
    // Collection space. `withdrawing` means this revision is the one that
    // takes the page out of its manual (§6.3), in which case it records the
    // text that was in force rather than a draft.
    //
    // **A page keeps its published text when there is no draft.** That is not
    // a nicety: since step 3 a page can be published because one of its
    // *files* changed, with nobody having touched the words — and taking the
    // empty draft as the new text would publish a blank page.
    //
    // `note` is this revision's own, which only a Collection page has (§6.2):
    // a manual publishes one note for the whole revision, so its pages pass
    // an empty one. Taken as an argument rather than set afterwards, because
    // document_page_revision is never updated — there is no UPDATE anywhere
    // in DocumentRevisionStore and this is not the place to add the first.
    //
    // `control` is §3.2's revision line, which every new revision carries.
    // Checked by the publishers before they get here, not again: a second
    // copy of a rule is how two answers start to disagree.
    bool write(const DocumentPage& page, const QString& spaceRevisionId, bool withdrawing,
               const DocumentRevisionControl& control, const QString& note = QString(),
               QString* newRevisionId = nullptr);

    QString errorString() const;

private:
    DocumentPageRepository& m_pages;
    DocumentRevisionStore&  m_revisions;
    DocumentSearchIndex&    m_search;
    DocumentAttachmentSets& m_attachments;
    QString                 m_errorString;
};
