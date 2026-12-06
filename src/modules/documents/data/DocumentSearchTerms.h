#pragma once

#include <QString>
#include <QStringList>

class QSqlQuery;

// **How a search box's words become a query**
// (document-attachments-search-spec.md §2.1, §2.2): splitting the text into
// words, the `LIKE` conditions that make every word count, the `IN` list of
// visible documents, and the few words either side of a match that a result
// is shown with.
//
// Split out of DocumentSearchQuery, which reached 300 lines when
// document-control-register-spec.md §3.8 added document numbers to it
// (CLAUDE.md §9). Plain functions over plain values, and the one place the
// quoting is written — a second query that bound its `LIKE` terms its own way
// would be a search that behaved differently depending on what it searched.
namespace DocumentSearchTerms {

// The words of a query. Anything that is not a letter or a digit separates
// them, so "5.2 fire" is two words and a document number typed with dashes
// still matches the number it was typed from.
QStringList wordsOf(const QString& text);

// A few words either side of the first match, so a result says why it is one.
QString extractAround(const QString& text, const QStringList& terms);

// "?, ?, ?" for an IN clause of n values.
QString placeholders(int count);

// "(x LIKE ? OR y LIKE ?) AND (…)" — one copy of `expression` per word,
// because every word must appear (§2.2).
QString allWordsCondition(const QString& expression, int termCount);

// Binds `%term%` once per field, for each word, in the order
// allWordsCondition() wrote them.
void bindLikeTerms(QSqlQuery& query, const QStringList& terms, int fieldsPerTerm);

} // namespace DocumentSearchTerms
