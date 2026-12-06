#pragma once

#include "modules/documents/data/DocumentNumberSearch.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

class DocumentSpaceRepository;
class QSqlDatabase;

// Running a search (document-attachments-search-spec.md §2.1, §2.2).
//
// Split from DocumentSearchIndex, which was 359 lines, by the rule in
// CLAUDE.md §9 — along the seam the spec itself draws: keeping the index up to
// date happens when a revision is published, and asking it a question happens
// when somebody types. Different callers, different moments, and now
// different files.
//
// **Three things are searched** (§2.2): page titles, including drafts; the
// text of each page's **latest published revision**; and attachment names and
// descriptions. Not the text inside attached files — reading inside a PDF
// needs a PDF library, which cannot be built with this project's Windows
// compiler, and inside a Word file needs an unzip library. The search box
// says so in its tooltip, so that nobody draws a conclusion from a search
// that could not have found what they were looking for.
//
// **Why the matching is done two ways.** The revision text goes through
// SQLite's FTS5 index, which the Qt that ships with this project does have
// (SQLite 3.53.0) — checked in tst_DocumentSearchIndex with a real CREATE
// VIRTUAL TABLE rather than assumed. That text is immutable, so an index over
// it can never be wrong; it only has to exist, which
// DocumentSearchIndex::fillInMissing() guarantees. Titles and attachment
// names change whenever somebody types, so they are matched **directly** with
// LIKE instead: a second copy of a mutable thing is a copy that can be stale,
// and a search that quietly misses a page is worse in this program than a
// search that takes a moment. They are short fields, and there is no number
// of them at this module's size that makes scanning them slow.
//
// FTS5 also matches **words** rather than substrings, which is the behaviour
// a manual wants: "drill" finds drills and drilling because each word is
// asked as a prefix, and does not find a word that merely contains those
// letters in the middle.
class DocumentSearchQuery
{
public:
    DocumentSearchQuery(QSqlDatabase& database, DocumentSpaceRepository& spaces);

    // One line of the results list (§2.1).
    struct Hit {
        enum class Kind {
            Page,
            Attachment,

            // document-control-register-spec.md §3.8: the document itself,
            // found by its document number. `pageId` is empty — there is no
            // page to open, only the document.
            Document,
        };

        Kind    kind = Kind::Page;
        QString pageId;
        QString spaceId;

        // The page's title, or the attachment's name.
        QString title;

        // "SMS Manual › Chapter 5" — built by the caller, which is what owns
        // the tree. Left empty here.
        QString trail;

        // A few words either side of the match, for the second line of the
        // result. Empty when the title itself is the match.
        QString extract;

        // §3.8: "its results show the number before the title". The number of
        // the document the hit is in, empty when that document has none.
        QString documentNumber;
    };

    // At least two characters (§2.1); fewer finds nothing rather than
    // everything. Several words means every word must appear.
    //
    // **Only spaces this installation can see** (§2.1): a vessel never finds
    // another vessel's page. Enforced by asking the space repository which
    // spaces are visible, which is the one place that rule lives.
    bool run(const QString& text, QList<Hit>* hits);

    QString errorString() const;

    // The words of a query, with everything that is not a letter or a digit
    // dropped — so a stray quote cannot become FTS5 syntax, and the LIKE half
    // and the FTS5 half are asked about exactly the same words. Public
    // because it is worth testing on its own.


private:
    bool visibleSpaceIds(QStringList* spaceIds);
    bool matchPageText(const QStringList& terms, const QStringList& spaceIds,
                       QList<Hit>* hits);
    bool matchTitles(const QStringList& terms, const QStringList& spaceIds, QList<Hit>* hits);
    // §3.8: documents found by their document number, and the numbers that
    // go in front of every other hit's title.
    bool matchDocumentNumbers(const QStringList& terms, const QStringList& spaceIds,
                              QList<Hit>* hits);

    bool matchAttachments(const QStringList& terms, const QStringList& spaceIds,
                          QList<Hit>* hits);

    QSqlDatabase&            m_database;
    DocumentSpaceRepository& m_spaces;

    // §3.8's two questions about document numbers, in a file of their own.
    DocumentNumberSearch     m_numbers;
    QString                  m_errorString;
};
