#pragma once

#include <QString>

class QSqlDatabase;

// What number the next revision of a page or of a whole document gets
// (document-control-register-spec.md §6).
//
// Split out of DocumentRevisionStore, which went past CLAUDE.md §9's ~300
// lines with it inside. It is also the one question in that class that is not
// simply a read or an append: **Rev 0** made the answer depend on the
// document's own starting number as well as on what it has published, which
// is a rule of its own and now has a file of its own.
//
// It holds SQL for the two revision tables and is used only by that
// repository, which is what §9 allows for a helper in the repository layer.
class DocumentRevisionNumbering
{
public:
    explicit DocumentRevisionNumbering(QSqlDatabase& database);

    // The highest number this page has published, plus one; or, when it has
    // published nothing, its document's `first_revision_number` — **0** for
    // every document created from this step on, 1 for the ones that already
    // existed, whose published history is never renumbered.
    //
    // Deleted revisions are counted, so a number is never reused: two
    // revisions claiming to be "Rev 3" of one document is not a thing a
    // record can survive.
    bool nextForPage(const QString& pageId, int* number);

    // The same for a whole document — a Manual's revision, or a File
    // document's.
    bool nextForDocument(const QString& documentId, int* number);

    QString errorString() const;

private:
    // **Read here rather than passed in by the caller.** Five callers ask for
    // a next number (both publishers, the revision writer, and the two
    // screens that show "This will be Rev N"), and a number carried through
    // five call chains is a number one of them will eventually carry wrongly
    // — which, for a controlled document, means a revision claiming to be a
    // revision it is not. The cost is that this reads two columns outside the
    // revision tables; it is still one statement in the repository layer, and
    // "what number comes next" has exactly one answer.
    bool read(const QString& highestSql, const QString& firstSql, const QString& id,
              int* number);

    QSqlDatabase& m_database;
    QString       m_errorString;
};
