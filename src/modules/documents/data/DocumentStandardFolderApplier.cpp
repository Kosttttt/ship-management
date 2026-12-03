#include "modules/documents/data/DocumentStandardFolderApplier.h"

#include "core/Vessel.h"
#include "core/VesselRepository.h"
#include "modules/documents/data/DocumentFolderRepository.h"
#include "modules/documents/data/DocumentLibraryScope.h"
#include "modules/documents/data/DocumentSql.h"
#include "modules/documents/data/DocumentStandardFolders.h"
#include "modules/documents/domain/DocumentFolder.h"

#include <QList>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

namespace {

const QString kColumns = QStringLiteral("id, parent_id, name, position");

DocumentStandardFolder folderFromRow(const QSqlQuery& query)
{
    DocumentStandardFolder folder;
    folder.id       = query.value(0).toString();
    folder.parentId = query.value(1).toString(); // NULL reads back empty
    folder.name     = query.value(2).toString();
    folder.position = query.value(3).toInt();
    return folder;
}

} // namespace

DocumentStandardFolderApplier::DocumentStandardFolderApplier(
    QSqlDatabase& database, DocumentLibraryScope& scope, DocumentFolderRepository& folders,
    VesselRepository& vessels)
    : m_database(database)
    , m_scope(scope)
    , m_folders(folders)
    , m_vessels(vessels)
{
}

bool DocumentStandardFolderApplier::existingFor(const QString& vesselId,
                                          const QString& standardFolderId, QString* folderId)
{
    folderId->clear();

    // Deleted rows included, deliberately — see applyTo()'s contract. Asked
    // directly rather than through DocumentFolderRepository::list(), which
    // leaves deleted folders out as every read of a library should.
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT id FROM document_folder"
                                 " WHERE standard_folder_id = ? AND %1")
                      .arg(DocumentSql::libraryCondition()));
    query.addBindValue(standardFolderId);
    DocumentSql::bindLibraryCondition(query, vesselId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not check this vessel's folders:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    if (query.next()) {
        *folderId = query.value(0).toString();
    }
    return true;
}

bool DocumentStandardFolderApplier::applyBranch(const QString& vesselId,
                                          const QString& standardParentId,
                                          const QString& libraryParentId, int* addedCount)
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1 FROM document_standard_folder"
                                 " WHERE is_deleted = 0 AND %2"
                                 " ORDER BY position, name COLLATE NOCASE")
                      .arg(kColumns, DocumentSql::siblingCondition()));
    DocumentSql::bindSiblingCondition(query, standardParentId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read the standard folders:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    QList<DocumentStandardFolder> level;
    while (query.next()) {
        level.append(folderFromRow(query));
    }

    for (const DocumentStandardFolder& standard : level) {
        QString folderId;
        if (!existingFor(vesselId, standard.id, &folderId)) {
            return false;
        }

        if (folderId.isEmpty()) {
            DocumentFolder folder;
            folder.vesselId         = vesselId;
            folder.parentId         = libraryParentId;
            folder.name             = standard.name;
            folder.position         = standard.position;
            folder.standardFolderId = standard.id;

            if (!m_folders.insert(folder, &folderId)) {
                m_errorString = m_folders.errorString();
                return false;
            }
            if (addedCount != nullptr) {
                *addedCount += 1;
            }
        }

        // Down one level, under whichever folder the library now has for this
        // standard row — the existing one when there was one, so a folder the
        // ship moved keeps the children it already had.
        if (!applyBranch(vesselId, standard.id, folderId, addedCount)) {
            return false;
        }
    }
    return true;
}

bool DocumentStandardFolderApplier::applyTo(const QString& vesselId, int* addedCount)
{
    m_errorString.clear();
    if (addedCount != nullptr) {
        *addedCount = 0;
    }

    if (vesselId.isEmpty()) {
        m_errorString = QStringLiteral(
            "The standard folders are for a vessel's library, not for the Company library.");
        return false;
    }

    // The library's own write rule, through the one place that decides it
    // (§4). DocumentFolderRepository::insert() refuses as well; this is so
    // the refusal names the library rather than the first folder.
    bool editable = false;
    if (!m_scope.mayEdit(vesselId, &editable)) {
        m_errorString = m_scope.errorString();
        return false;
    }
    if (!editable) {
        m_errorString = DocumentLibraryScope::refusalFor(vesselId);
        return false;
    }

    return applyBranch(vesselId, QString(), QString(), addedCount);
}

bool DocumentStandardFolderApplier::applyToAllVessels(int* addedCount)
{
    m_errorString.clear();
    if (addedCount != nullptr) {
        *addedCount = 0;
    }

    QList<Vessel> vessels;
    if (!m_vessels.list(&vessels)) { // active vessels, already scoped
        m_errorString = m_vessels.errorString();
        return false;
    }

    for (const Vessel& vessel : vessels) {
        // A library this installation may not change is skipped rather than
        // refused: on a vessel, "apply to every library I can see" means its
        // own, and the Company library is not a vessel's at all.
        bool editable = false;
        if (!m_scope.mayEdit(vessel.id, &editable)) {
            m_errorString = m_scope.errorString();
            return false;
        }
        if (!editable) {
            continue;
        }

        int added = 0;
        if (!applyTo(vessel.id, &added)) {
            return false;
        }
        if (addedCount != nullptr) {
            *addedCount += added;
        }
    }
    return true;
}

QString DocumentStandardFolderApplier::errorString() const
{
    return m_errorString;
}
