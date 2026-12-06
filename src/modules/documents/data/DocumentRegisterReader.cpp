#include "modules/documents/data/DocumentRegisterReader.h"

#include "core/LookupItemRepository.h"
#include "modules/documents/data/DocumentAppliesTo.h"
#include "modules/documents/data/DocumentReviews.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/data/DocumentSql.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

DocumentRegisterReader::DocumentRegisterReader(QSqlDatabase&            database,
                                               DocumentSpaceRepository& documents,
                                               DocumentAppliesTo&       appliesTo,
                                               DocumentReviews&         reviews,
                                               LookupItemRepository&    lookups)
    : m_database(database)
    , m_documents(documents)
    , m_appliesTo(appliesTo)
    , m_reviews(reviews)
    , m_lookups(lookups)
{
}

bool DocumentRegisterReader::latestDocumentRevisions(QHash<QString, LatestRevision>* byDocument)
{
    byDocument->clear();

    // The highest-numbered live revision of each document, in one pass. The
    // sub-select is the per-document maximum; the outer row is that
    // revision's own columns, which is what the register shows.
    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral(
            "SELECT r.space_id, r.number, r.change_type_id, r.effective_date"
            " FROM document_space_revision r"
            " WHERE r.is_deleted = 0"
            "   AND r.number = (SELECT MAX(number) FROM document_space_revision"
            "                    WHERE space_id = r.space_id AND is_deleted = 0)"))) {
        m_errorString = QStringLiteral("Could not read the documents' revisions:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    while (query.next()) {
        LatestRevision latest;
        latest.number        = query.value(1).toInt();
        latest.changeTypeId  = query.value(2).toString();
        latest.effectiveDate = DocumentSql::fromDateText(query.value(3).toString());
        byDocument->insert(query.value(0).toString(), latest);
    }
    return true;
}

bool DocumentRegisterReader::latestPageRevisions(QHash<QString, LatestRevision>* byDocument)
{
    byDocument->clear();

    // **A Collection's pages are published one at a time**, so the document
    // itself has no revision number — but it does have a most recent
    // revision, and that is what its review date is counted from (§3.6). The
    // newest by publication time rather than by number, because two pages'
    // numbers are not comparable with each other.
    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral(
            "SELECT p.space_id, r.change_type_id, r.effective_date, r.created_at"
            " FROM document_page_revision r"
            "  JOIN document_page p ON p.id = r.page_id"
            " WHERE r.is_deleted = 0 AND p.is_deleted = 0"
            " ORDER BY r.created_at"))) {
        m_errorString = QStringLiteral("Could not read the pages' revisions:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    // Ordered oldest first, so the last row written for a document wins and
    // the newest is what stays.
    while (query.next()) {
        LatestRevision latest;
        latest.changeTypeId  = query.value(1).toString();
        latest.effectiveDate = DocumentSql::fromDateText(query.value(2).toString());
        byDocument->insert(query.value(0).toString(), latest);
    }
    return true;
}

bool DocumentRegisterReader::rows(const QString& vesselId, bool includeArchived,
                                  const QDate& today, QList<Row>* rows)
{
    m_errorString.clear();
    rows->clear();

    QList<DocumentSpace> documents;
    if (!m_documents.listIn(vesselId, &documents, includeArchived)) {
        m_errorString = m_documents.errorString();
        return false;
    }

    QHash<QString, LatestRevision> documentRevisions;
    QHash<QString, LatestRevision> pageRevisions;
    QHash<QString, QDate>          reviewDates;
    QHash<QString, QString>        changeTypeNames;
    QHash<QString, QString>        departmentNames;
    QHash<QString, QStringList>    typeIds;
    QHash<QString, QStringList>    vesselIds;

    if (!latestDocumentRevisions(&documentRevisions) || !latestPageRevisions(&pageRevisions)) {
        return false;
    }
    if (!m_reviews.latestDates(&reviewDates)) {
        m_errorString = m_reviews.errorString();
        return false;
    }
    if (!m_lookups.namesFor(LookupList::documentChangeType(), &changeTypeNames)
        || !m_lookups.namesFor(LookupList::documentDepartment(), &departmentNames)) {
        m_errorString = m_lookups.errorString();
        return false;
    }
    if (!m_appliesTo.allTypeIds(&typeIds) || !m_appliesTo.allVesselIds(&vesselIds)) {
        m_errorString = m_appliesTo.errorString();
        return false;
    }

    for (const DocumentSpace& document : documents) {
        Row row;
        row.document = document;

        // A Manual's and a File's own revision; a Collection has none of its
        // own and falls back to its newest page for the change type and the
        // effective date.
        const LatestRevision own  = documentRevisions.value(document.id);
        const LatestRevision page = pageRevisions.value(document.id);
        const LatestRevision latest =
            own.number.has_value() ? own : (document.kind == SpaceKind::Collection ? page : own);

        // The number is only ever the document's own: a Collection shows "—"
        // in the Rev column because its pages each carry their own.
        row.revisionNumber = own.number;
        row.changeTypeName = changeTypeNames.value(latest.changeTypeId);
        row.effectiveDate  = latest.effectiveDate;
        row.ownerName      = departmentNames.value(document.ownerDepartmentId);

        row.appliesTo.mode      = document.appliesTo;
        row.appliesTo.typeIds   = typeIds.value(document.id);
        row.appliesTo.vesselIds = vesselIds.value(document.id);

        // §3.6 and §3.3, both computed in the domain so that every screen
        // asking them gets the same answer (CLAUDE.md §6.7).
        row.nextReviewDue = nextReviewDue(row.effectiveDate, reviewDates.value(document.id),
                                          document.reviewIntervalMonths);
        const bool hasRevision = own.number.has_value() || page.effectiveDate.isValid()
                                 || !page.changeTypeId.isEmpty()
                                 || pageRevisions.contains(document.id);
        row.status = documentStatus(document.isArchived(), hasRevision);

        // §3.6's amber and red, decided against the day asked about rather
        // than against "now", so a test can ask what the register looked
        // like on a given date.
        row.reviewUrgency = ::reviewUrgency(row.nextReviewDue, today);

        rows->append(row);
    }
    return true;
}

bool DocumentRegisterReader::rowFor(const QString& documentId, const QDate& today,
                                    std::optional<Row>* row)
{
    *row = std::nullopt;

    std::optional<DocumentSpace> document;
    if (!m_documents.findById(documentId, &document)) {
        m_errorString = m_documents.errorString();
        return false;
    }
    if (!document.has_value()) {
        return true;
    }

    // The whole library rather than one row: this is one repository read
    // either way (§8), and reading it the same way means there is one
    // implementation of a register row and not two.
    QList<Row> all;
    if (!rows(document->vesselId, /*includeArchived=*/true, today, &all)) {
        return false;
    }
    for (const Row& candidate : all) {
        if (candidate.document.id == documentId) {
            *row = candidate;
            break;
        }
    }
    return true;
}

QString DocumentRegisterReader::errorString() const
{
    return m_errorString;
}
