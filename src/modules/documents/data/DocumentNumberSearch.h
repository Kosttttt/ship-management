#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

class QSqlDatabase;

// **Searching by document number** (document-control-register-spec.md §3.8):
// "The existing search also matches document number, and its results show the
// number before the title."
//
// Two questions about `document_space.document_number`, which is why they are
// together and in their own file: which documents a query's words match, and
// what number each visible document has — the second being what puts a number
// in front of a page's title in the result list.
//
// It takes the visible document ids rather than working them out: which
// documents this installation may see is DocumentSpaceRepository's answer and
// only its answer (CLAUDE.md §3), and DocumentSearchQuery has already asked
// it.
class DocumentNumberSearch
{
public:
    explicit DocumentNumberSearch(QSqlDatabase& database);

    // One document whose number matched.
    struct Match {
        QString documentId;
        QString name;
        QString number;
    };

    // The documents whose number matches every word, in number order.
    // Documents with no number are never matched: an empty number is not a
    // number anybody searched for.
    bool matching(const QStringList& terms, const QStringList& documentIds,
                  QList<Match>* matches);

    // Every visible document's number, for the numbers shown in front of the
    // other results' titles. Documents with no number are included as an
    // empty string, which reads as "no number" at the call site.
    bool all(const QStringList& documentIds, QHash<QString, QString>* byDocument);

    QString errorString() const { return m_errorString; }

private:
    QSqlDatabase& m_database;
    QString       m_errorString;
};
