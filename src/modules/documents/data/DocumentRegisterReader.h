#pragma once

#include "core/LookupItem.h"
#include "modules/documents/domain/DocumentControl.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QDate>
#include <QHash>
#include <QList>
#include <QString>

#include <optional>

class DocumentAppliesTo;
class DocumentReviews;
class DocumentSpaceRepository;
class LookupItemRepository;
class QSqlDatabase;

// What **the register** shows (document-control-register-spec.md §3.7): every
// document of one library, with its number, revision, effective date, change
// type, owner, applies-to and next review date.
//
// **One query for the revisions, not one per document** (§8). A register of a
// company's whole document set is the screen most likely to be opened on a
// slow machine with a few hundred documents in it, and a per-row read would
// be a few hundred round trips.
//
// It reads; it decides nothing. Status, the next review date and whether a
// document applies to a vessel are domain functions over these values
// (DocumentControl), so the register, the overview and the alert provider
// cannot disagree about any of them.
class DocumentRegisterReader
{
public:
    DocumentRegisterReader(QSqlDatabase& database, DocumentSpaceRepository& documents,
                           DocumentAppliesTo& appliesTo, DocumentReviews& reviews,
                           LookupItemRepository& lookups);

    // One line of the register.
    struct Row {
        DocumentSpace document;

        // The document's own revision number, where it has one. **Absent in a
        // Collection**, whose pages are published one at a time and each
        // carry their own — and absent, in any kind, before anything has been
        // published. An optional because Rev 0 is a real number (§6).
        std::optional<int> revisionNumber;

        // The latest revision's change type and effective date. For a
        // Collection these come from its most recently published page, which
        // is what "the latest revision" means for a document whose pages are
        // issued separately.
        QString changeTypeName;
        QDate   effectiveDate;

        // The owner department's name, retired entries included: a document
        // that names a retired department still has to show it (§4).
        QString ownerName;

        // What the document applies to, assembled for the "Applies to"
        // column and for the filter.
        DocumentAppliesToSet appliesTo;

        // §3.6, computed: the later of (latest effective date, latest
        // recorded review) plus the interval. Invalid when there is no
        // interval or nothing to count from.
        QDate nextReviewDue;

        // §3.3, computed except for Archived.
        DocumentStatus status = DocumentStatus::Draft;

        // §3.6: amber within 30 days, red once the day has passed.
        ReviewUrgency reviewUrgency = ReviewUrgency::None;
    };

    // Every document of one library — an empty `vesselId` being the Company
    // library. `includeArchived` follows §3.5's "Show archived".
    //
    // `today` is passed in rather than read here, so a test can ask what the
    // register looks like on a given day (CLAUDE.md §6.7).
    // One document, composed by exactly the same code as a register row, so
    // the overview and the register can never disagree about a status or a
    // review date (§8). Absent when the document is no longer there.
    bool rowFor(const QString& documentId, const QDate& today, std::optional<Row>* row);

    bool rows(const QString& vesselId, bool includeArchived, const QDate& today,
              QList<Row>* rows);

    QString errorString() const;

private:
    // The latest published revision of every document in one query: its
    // number, change type and effective date.
    struct LatestRevision {
        std::optional<int> number;
        QString            changeTypeId;
        QDate              effectiveDate;
    };

    bool latestDocumentRevisions(QHash<QString, LatestRevision>* byDocument);
    bool latestPageRevisions(QHash<QString, LatestRevision>* byDocument);

    QSqlDatabase&            m_database;
    DocumentSpaceRepository& m_documents;
    DocumentAppliesTo&       m_appliesTo;
    DocumentReviews&         m_reviews;
    LookupItemRepository&    m_lookups;
    QString                  m_errorString;
};
