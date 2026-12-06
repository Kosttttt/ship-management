#include "modules/documents/ui/DocumentRevisionLines.h"

#include "core/LookupItemRepository.h"
#include "core/LookupListDefaults.h"
#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentRevisionLine.h"

#include <QDate>

#include <optional>

DocumentRevisionLines::DocumentRevisionLines(DocumentRevisionStore& revisions,
                                             LookupItemRepository&  lookups)
    : m_revisions(revisions)
    , m_lookups(lookups)
{
}

const QHash<QString, QString>& DocumentRevisionLines::changeTypeNames()
{
    if (!m_changeTypesRead) {
        m_changeTypesRead = true;
        if (!m_lookups.namesFor(LookupList::documentChangeType(), &m_changeTypes)) {
            m_errorString = m_lookups.errorString();
        }
    }
    return m_changeTypes;
}

QString DocumentRevisionLines::forDocument(const QString& documentId)
{
    std::optional<DocumentSpaceRevision> latest;
    if (!m_revisions.latestSpaceRevision(documentId, &latest)) {
        m_errorString = m_revisions.errorString();
        return QString();
    }
    if (!latest.has_value()) {
        return QString();
    }

    return DocumentRevisionLine::fullOrPublished(
        latest->number, changeTypeNames().value(latest->changeTypeId), latest->effectiveDate,
        latest->publishedAtUtc, QDate::currentDate());
}

QString DocumentRevisionLines::forPage(const DocumentPageState& state)
{
    if (!state.hasPublished) {
        return QString();
    }

    return DocumentRevisionLine::fullOrPublished(
        state.displayNumber(), changeTypeNames().value(state.published.changeTypeId),
        state.published.effectiveDate, state.published.publishedAtUtc, QDate::currentDate());
}
