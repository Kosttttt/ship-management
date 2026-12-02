#pragma once

#include <QString>

class QSqlDatabase;

// Keeping the search index up to date
// (document-attachments-search-spec.md §2.3).
//
// Two things, written at the same moment and for the same reason: a published
// revision's **plain text**, stored next to its content because page content
// is HTML and searching HTML matches tags, and the **FTS5 index row** over
// that text.
//
// This is the one stored derived value CLAUDE.md §6.7 has no quarrel with,
// and the reason is the whole of why: the row it belongs to is immutable. A
// page revision is never edited, so its plain text can never go stale —
// unlike a certificate's status, which §6.7 forbids storing because it is
// true only on the day it was written.
//
// Asking the index a question is DocumentSearchQuery, beside this class: this
// one is written to when a revision is published, that one is read when
// somebody types.
class DocumentSearchIndex
{
public:
    explicit DocumentSearchIndex(QSqlDatabase& database);

    // Called when a revision is published, inside the publisher's
    // transaction — so a revision and the means of finding it arrive
    // together or not at all.
    bool indexRevision(const QString& pageRevisionId, const QString& pageId,
                       const QString& content);

    // Fills in the plain text and the index rows for revisions published
    // before migration 015, and repairs any row that has gone missing since
    // (§2.3). Runs every time the Documents screen opens, and does nothing,
    // cheaply, when there is nothing to do.
    //
    // Reports how many it filled in, which is what the test asserts on.
    bool fillInMissing(int* filledIn = nullptr);

    QString errorString() const;

private:
    QSqlDatabase& m_database;
    QString       m_errorString;
};
