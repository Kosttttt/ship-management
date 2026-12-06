#pragma once

#include <QDate>
#include <QHash>
#include <QList>
#include <QString>

class QSqlDatabase;

// One recorded review: somebody looked at the document and found **no change
// needed** (document-control-register-spec.md §3.6). A review that does find
// a change needed is simply a new revision, so there is nothing to record.
struct DocumentReview {
    QString id;
    QString documentId;
    QDate   reviewedOn; // a calendar date (CLAUDE.md §6.3)
    QString note;
};

// `document_review` — the only file holding SQL for that table
// (CLAUDE.md §4 rule 2).
class DocumentReviews
{
public:
    DocumentReviews(QSqlDatabase& database, const QString& nodeId);

    // Newest first, for the document's own history of reviews.
    bool listFor(const QString& documentId, QList<DocumentReview>* reviews);

    // The latest review date of **every** document, in one query — what the
    // register and the alert count need, neither of which may read one row
    // per document (§8).
    bool latestDates(QHash<QString, QDate>* byDocument);

    // ⋯ → Record review… (§3.6). No permission check: the caller has already
    // asked, through DocumentSpaceRepository.
    bool record(const QString& documentId, const QDate& reviewedOn, const QString& note,
                QString* newId = nullptr);

    QString errorString() const;

private:
    QSqlDatabase& m_database;
    QString       m_nodeId;
    QString       m_errorString;
};
