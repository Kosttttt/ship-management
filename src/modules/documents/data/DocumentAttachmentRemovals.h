#pragma once

#include <QString>

class DocumentAttachmentRepository;
class DocumentAttachmentSets;
class QSqlDatabase;

// Taking an attached file off a page
// (document-attachments-search-spec.md §1.2, §1.3).
//
// Its own class beside DocumentAttachmentRepository, exactly as
// DocumentPageRemovals sits beside DocumentPageRepository — and for the same
// two reasons: removal is a set of rules of its own, and nothing that only
// reads or adds a file needs them.
//
// **The rule it exists for:** a *published* file is not deleted when somebody
// presses Remove. It is marked, stays in the list struck through, and leaves
// when the page's next revision is published — because taking a controlled
// form out of a manual is a change to the manual, and belongs in a revision
// like any other. Until then it can be undone.
//
// A file that has never been published has no revision for its removal to be
// recorded in, so marking it would mark it forever. That one goes now.
class DocumentAttachmentRemovals
{
public:
    DocumentAttachmentRemovals(QSqlDatabase& database, DocumentAttachmentRepository& attachments,
                               DocumentAttachmentSets& sets);

    // Marks a file to be taken out of the page's next published revision, or
    // takes that mark off again.
    bool setRemovePending(const QString& attachmentId, bool pending);

    // True when the last removal deleted the file outright rather than
    // marking it. The screen needs to know which happened so it can say the
    // right thing — "it goes with the next revision" is wrong if it has
    // already gone.
    bool deletedOutright() const { return m_deletedOutright; }

    QString errorString() const { return m_errorString; }

private:
    QSqlDatabase&                 m_database;
    DocumentAttachmentRepository& m_attachments;
    DocumentAttachmentSets&       m_sets;
    QString                       m_errorString;
    bool                          m_deletedOutright = false;
};
