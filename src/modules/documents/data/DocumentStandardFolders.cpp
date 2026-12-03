#include "modules/documents/data/DocumentStandardFolders.h"

#include "modules/documents/data/DocumentLibraryScope.h"
#include "modules/documents/data/DocumentSql.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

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

// The structure from §1 of the spec, which is the developer's own library.
// A name with an empty parent is a top-level folder; the others name their
// parent by the position it was given here.
struct SeedFolder {
    const char* name;
    int         parent; // -1 for the top level, otherwise an index into this list
};

const SeedFolder kSeed[] = {
    {"Shipboard manuals", -1},
    {"Drawings", -1},
    {"General", 1},
    {"Hull", 1},
    {"Engine", 1},
};

// The one sentence this class refuses with, so three menu items refuse in
// the same words (§4).
QString officeOnlyRefusal()
{
    return QStringLiteral(
        "The standard vessel folders are defined at the office and cannot be changed here.");
}

} // namespace

DocumentStandardFolders::DocumentStandardFolders(QSqlDatabase&         database,
                                                 DocumentLibraryScope& scope,
                                                 const QString&        nodeId)
    : m_database(database)
    , m_scope(scope)
    , m_nodeId(nodeId)
{
}

bool DocumentStandardFolders::officeOnly()
{
    if (m_scope.mayEditStandardStructure()) {
        return true;
    }
    m_errorString = officeOnlyRefusal();
    return false;
}

bool DocumentStandardFolders::list(QList<DocumentStandardFolder>* folders)
{
    m_errorString.clear();
    folders->clear();

    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral("SELECT %1 FROM document_standard_folder"
                                   " WHERE is_deleted = 0"
                                   " ORDER BY position, name COLLATE NOCASE")
                        .arg(kColumns))) {
        m_errorString = QStringLiteral("Could not read the standard folders:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    while (query.next()) {
        folders->append(folderFromRow(query));
    }
    return true;
}

bool DocumentStandardFolders::create(const QString& parentId, const QString& name,
                                     QString* newId)
{
    m_errorString.clear();

    if (!officeOnly()) {
        return false;
    }
    if (name.trimmed().isEmpty()) {
        m_errorString = QStringLiteral("A folder needs a name.");
        return false;
    }

    int       position = 0;
    QSqlQuery next(m_database);
    next.prepare(QStringLiteral("SELECT COALESCE(MAX(position), -1) + 1"
                                " FROM document_standard_folder"
                                " WHERE is_deleted = 0 AND %1")
                     .arg(DocumentSql::siblingCondition()));
    DocumentSql::bindSiblingCondition(next, parentId);
    if (next.exec() && next.next()) {
        position = next.value(0).toInt();
    }

    const QString id  = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString now = DocumentSql::nowUtc();

    QSqlQuery insert(m_database);
    insert.prepare(QStringLiteral(
        "INSERT INTO document_standard_folder"
        " (id, parent_id, name, position, created_at, created_by, updated_at, updated_by,"
        "  is_deleted, origin_node, revision)"
        " VALUES (?, ?, ?, ?, ?, ?, ?, ?, 0, ?, 1)"));
    insert.addBindValue(id);
    insert.addBindValue(DocumentSql::nullableText(parentId));
    insert.addBindValue(name.trimmed());
    insert.addBindValue(position);
    insert.addBindValue(now);
    insert.addBindValue(DocumentSql::systemUser());
    insert.addBindValue(now);
    insert.addBindValue(DocumentSql::systemUser());
    insert.addBindValue(m_nodeId);

    if (!insert.exec()) {
        m_errorString = QStringLiteral("Could not create the standard folder:\n%1")
                            .arg(insert.lastError().text());
        return false;
    }
    if (newId != nullptr) {
        *newId = id;
    }
    return true;
}

bool DocumentStandardFolders::rename(const QString& id, const QString& name)
{
    m_errorString.clear();

    if (!officeOnly()) {
        return false;
    }
    if (name.trimmed().isEmpty()) {
        m_errorString = QStringLiteral("A folder needs a name.");
        return false;
    }

    // Renaming a standard folder deliberately does **not** rename the
    // folders already created from it in each vessel library (§2: Apply never
    // renames anything). The structure is a template for what to add next,
    // not a master copy that reaches into every ship.
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE document_standard_folder SET"
                                 "  name = ?, updated_at = ?, updated_by = ?,"
                                 "  revision = revision + 1"
                                 " WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(name.trimmed());
    query.addBindValue(DocumentSql::nowUtc());
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(id);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not rename the standard folder:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    return query.numRowsAffected() > 0;
}

bool DocumentStandardFolders::softDelete(const QString& id)
{
    m_errorString.clear();

    if (!officeOnly()) {
        return false;
    }

    // Children go with it, because a standard folder whose parent is gone
    // would be applied to the top of every library instead of where the
    // office put it. The folders already created in the libraries stay: §2
    // says Apply never deletes anything, and taking a row out of the template
    // is not a decision about a ship's own library.
    QSqlQuery children(m_database);
    children.prepare(QStringLiteral("SELECT id FROM document_standard_folder"
                                    " WHERE is_deleted = 0 AND parent_id = ?"));
    children.addBindValue(id);
    if (!children.exec()) {
        m_errorString = QStringLiteral("Could not read the standard folders:\n%1")
                            .arg(children.lastError().text());
        return false;
    }
    QStringList childIds;
    while (children.next()) {
        childIds.append(children.value(0).toString());
    }
    for (const QString& childId : childIds) {
        if (!softDelete(childId)) {
            return false;
        }
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE document_standard_folder SET"
                                 "  is_deleted = 1, updated_at = ?, updated_by = ?,"
                                 "  revision = revision + 1"
                                 " WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(DocumentSql::nowUtc());
    query.addBindValue(DocumentSql::systemUser());
    query.addBindValue(id);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not delete the standard folder:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    return query.numRowsAffected() > 0;
}

bool DocumentStandardFolders::ensureSeeded(int* createdCount)
{
    m_errorString.clear();
    if (createdCount != nullptr) {
        *createdCount = 0;
    }

    if (!m_scope.mayEditStandardStructure()) {
        return true; // nothing to seed on a vessel; the office sends it in step 6
    }

    // **Any row at all, deleted ones included.** An office that cleared the
    // structure on purpose must not find it back the next time the screen is
    // opened — the same rule DocumentVesselSpaces used for the spaces it
    // created, and for the same reason.
    QSqlQuery existing(m_database);
    if (!existing.exec(QStringLiteral("SELECT COUNT(*) FROM document_standard_folder"))
        || !existing.next()) {
        m_errorString = QStringLiteral("Could not check the standard folders:\n%1")
                            .arg(existing.lastError().text());
        return false;
    }
    if (existing.value(0).toInt() > 0) {
        return true;
    }

    const int   count = static_cast<int>(sizeof(kSeed) / sizeof(kSeed[0]));
    QStringList ids;
    ids.resize(count);

    for (int i = 0; i < count; ++i) {
        const QString parentId = kSeed[i].parent < 0 ? QString() : ids.at(kSeed[i].parent);
        QString       newId;
        if (!create(parentId, QString::fromUtf8(kSeed[i].name), &newId)) {
            return false;
        }
        ids[i] = newId;
        if (createdCount != nullptr) {
            *createdCount += 1;
        }
    }
    return true;
}

QString DocumentStandardFolders::errorString() const
{
    return m_errorString;
}
