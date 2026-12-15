#pragma once

#include <QString>

class DocumentAttachmentRemovals;
class DocumentAttachmentRepository;
class DocumentAttachmentSets;
class DocumentAttachmentVersions;
class DocumentHistoryReader;
class DocumentDraftSnapshots;
class DocumentPageRepository;
class QSqlDatabase;

// Putting an old revision of a page back (document-history-spec.md §5).
//
// **It restores into the draft and never publishes.** That is the whole rule,
// and the reason this is a service and not a button: restoring is an edit
// like any other, so it goes out the normal way — on its own in a Collection
// space, or as part of the manual's next revision — and ISM's rule that only
// a published revision counts stays true. A Restore that wrote a new
// published revision by itself would put a manual at Rev 9 with no statement
// of what changed, and a page back in force that nobody had agreed to.
//
// Refusing it on a read-only space happens **here**, not only in the greying
// of a button: a vessel cannot restore into a company manual (§4.3), and the
// screen is not where that is decided (CLAUDE.md §4 rule 3).
class DocumentRestorer
{
public:
    DocumentRestorer(QSqlDatabase& database, DocumentPageRepository& pages,
                     DocumentHistoryReader& history, DocumentAttachmentRepository& attachments,
                     DocumentAttachmentRemovals& removals, DocumentAttachmentSets& sets,
                     DocumentAttachmentVersions& versions,
                     DocumentDraftSnapshots&     snapshots);

    // Copies that revision's title and content into its page's draft,
    // replacing whatever draft was there. Whether to ask first is the
    // screen's business, which is why this takes no "confirmed" flag — a
    // service that trusted one would be a service that could be told not to
    // ask.
    //
    // **The draft it replaces is kept first**
    // (documents-polish-before-import-spec.md §1). Restoring used to be
    // the one action that could throw away unpublished work outright —
    // the dialog warned about it and that was all. Now the copy goes in
    // ahead of the write, so changing your mind costs nothing.
    //
    // Here and not in the dialog, because it is a rule and not a courtesy:
    // every route that restores goes through this one function
    // (CLAUDE.md §4 rule 3).
    //
    // Pictures need nothing copied: the revision refers to images that are
    // still there, because `document_image` is never changed (§5).
    bool restoreIntoDraft(const QString& pageRevisionId);

    QString errorString() const;

private:
    // The files that revision was published with, back into the draft set
    // (§1.2 of document-attachments-search-spec.md): an old revision's form
    // is as much a part of it as its words.
    bool restoreAttachments(const QString& pageId, const QString& pageRevisionId);

    QSqlDatabase&                 m_database;
    DocumentPageRepository&       m_pages;
    DocumentHistoryReader&        m_history;
    DocumentAttachmentRepository& m_attachments;
    DocumentAttachmentRemovals&   m_removals;
    DocumentAttachmentSets&       m_sets;
    DocumentAttachmentVersions&   m_versions;

    // §1: the earlier copies of the draft, so a restore keeps what it
    // replaces.
    DocumentDraftSnapshots&       m_snapshots;
    QString                       m_errorString;
};
