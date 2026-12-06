#pragma once

#include "modules/documents/domain/DocumentControl.h"

#include <QDate>
#include <QString>
#include <QStringList>

class DocumentAppliesTo;
class DocumentReviews;
class DocumentSpaceRepository;
class QSqlDatabase;

// What the **Properties…** dialog saves, and what Archive, Unarchive and
// Record review… write (document-control-register-spec.md §3.1, §3.5, §3.6).
//
// Beside DocumentSpaceRepository and DocumentSpaceWrites rather than in
// either, because both were already near CLAUDE.md §9's ~300 lines and this
// is a seam the module already uses on the pages side: the repository answers
// "which documents are there and who may touch them", DocumentSpaceWrites
// holds the four structural writes, and this holds the control data.
//
// **Permission is asked, not re-decided**: every write here goes through
// DocumentSpaceRepository::findEditable() — or findArchivable() for the one
// write that must work on an archived document — so §4 and §3.5 each have one
// implementation.
class DocumentControlWrites
{
public:
    DocumentControlWrites(QSqlDatabase& database, DocumentSpaceRepository& documents,
                          DocumentAppliesTo& appliesTo, DocumentReviews& reviews);

    // Everything the Properties… dialog holds. The title is a rename and
    // stays with DocumentSpaceWrites, which already owns it.
    //
    // `reviewIntervalMonths` 0 or less means "no periodic review", stored as
    // NULL. `appliesTo` of All ignores the two lists, which is why they are
    // taken together and not saved one at a time.
    struct Properties {
        QString     documentNumber;
        QString     ownerDepartmentId;
        AppliesTo   appliesTo = AppliesTo::All;
        QStringList typeIds;
        QStringList vesselIds;
        int         reviewIntervalMonths = 0;
    };

    // The document row and its applies-to rows **in one transaction** (§7):
    // a document left with the old vessels and the new mode would apply to a
    // set nobody chose.
    bool saveProperties(const QString& documentId, const Properties& properties);

    // §3.5. The reason is required: "archived, no reason given" is the line
    // an auditor asks about, so it is better refused than stored.
    bool archive(const QString& documentId, const QString& reason);

    // Back into use. It keeps the reason it was archived with, as the record
    // of a document that came back.
    bool unarchive(const QString& documentId);

    // §3.6: a review that found no change needed.
    bool recordReview(const QString& documentId, const QDate& reviewedOn, const QString& note);

    QString errorString() const;

private:
    QSqlDatabase&            m_database;
    DocumentSpaceRepository& m_documents;
    DocumentAppliesTo&       m_appliesTo;
    DocumentReviews&         m_reviews;
    QString                  m_errorString;
};
