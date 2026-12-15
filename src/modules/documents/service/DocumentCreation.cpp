#include "modules/documents/service/DocumentCreation.h"

#include "core/TransactionScope.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentSpaceWrites.h"
#include "modules/documents/domain/DocumentWords.h"

#include <QSqlDatabase>
#include <QSqlError>

DocumentCreation::DocumentCreation(QSqlDatabase& database, DocumentSpaceWrites& documents,
                                   DocumentPageRepository& pages)
    : m_database(database)
    , m_documents(documents)
    , m_pages(pages)
{
}

bool DocumentCreation::create(const QString& vesselId, const QString& folderId,
                              const QString& name, SpaceKind kind,
                              const QString& description, QString* newDocumentId,
                              QString* newPageId, const QString& documentNumber)
{
    m_errorString.clear();
    if (newDocumentId != nullptr) {
        newDocumentId->clear();
    }
    if (newPageId != nullptr) {
        newPageId->clear();
    }

    // Both rows or neither (see the header).
    TransactionScope transaction(m_database);
    if (!transaction.isOpen()) {
        m_errorString = QStringLiteral("Could not start writing:\n%1")
                            .arg(m_database.lastError().text());
        return false;
    }

    QString documentId;
    if (!m_documents.create(vesselId, folderId, name, kind, description, &documentId,
                            documentNumber)) {
        // The repository's own words: it is the one that knows whether this
        // library may be written to at all (§4 of the library spec).
        m_errorString = m_documents.errorString();
        return false;
    }

    // §5: a Manual gets "1 General", a Collection "New page", a File
    // document nothing — which DocumentWords answers, so the names are in
    // one place with every other word about a document's children.
    const QString firstTitle = DocumentWords::firstChildTitle(kind);
    QString       pageId;
    if (!firstTitle.isEmpty()) {
        if (!m_pages.create(documentId, QString(), firstTitle, &pageId)) {
            m_errorString = m_pages.errorString();
            return false;
        }
    }

    if (!transaction.commit()) {
        m_errorString = QStringLiteral("Could not create the document:\n%1")
                            .arg(m_database.lastError().text());
        return false;
    }

    if (newDocumentId != nullptr) {
        *newDocumentId = documentId;
    }
    if (newPageId != nullptr) {
        *newPageId = pageId;
    }
    return true;
}

QString DocumentCreation::errorString() const
{
    return m_errorString;
}
