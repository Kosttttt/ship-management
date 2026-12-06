#include "modules/documents/data/DocumentAppliesTo.h"

#include "modules/documents/data/DocumentSql.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QUuid>

DocumentAppliesTo::DocumentAppliesTo(QSqlDatabase& database, const QString& nodeId)
    : m_database(database)
    , m_nodeId(nodeId)
{
}

bool DocumentAppliesTo::setFor(const QString& documentId, AppliesTo mode,
                               DocumentAppliesToSet* set)
{
    m_errorString.clear();
    *set      = DocumentAppliesToSet();
    set->mode = mode;

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT vessel_type_id, vessel_id FROM document_applies_to"
                                 " WHERE document_id = ? AND is_deleted = 0"));
    query.addBindValue(documentId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read which vessels this applies to:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    while (query.next()) {
        // Exactly one of the two is set — migration 018 has a CHECK saying
        // so — so an empty value simply means "this is the other kind".
        const QString typeId   = query.value(0).toString();
        const QString vesselId = query.value(1).toString();
        if (!typeId.isEmpty()) {
            set->typeIds.append(typeId);
        } else if (!vesselId.isEmpty()) {
            set->vesselIds.append(vesselId);
        }
    }
    return true;
}

bool DocumentAppliesTo::allOf(const QString& column, QHash<QString, QStringList>* byDocument)
{
    m_errorString.clear();
    byDocument->clear();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT document_id, %1 FROM document_applies_to"
                                 " WHERE is_deleted = 0 AND %1 IS NOT NULL")
                      .arg(column));

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not read which vessels documents apply to:\n%1")
                            .arg(query.lastError().text());
        return false;
    }
    while (query.next()) {
        (*byDocument)[query.value(0).toString()].append(query.value(1).toString());
    }
    return true;
}

bool DocumentAppliesTo::allTypeIds(QHash<QString, QStringList>* byDocument)
{
    return allOf(QStringLiteral("vessel_type_id"), byDocument);
}

bool DocumentAppliesTo::allVesselIds(QHash<QString, QStringList>* byDocument)
{
    return allOf(QStringLiteral("vessel_id"), byDocument);
}

bool DocumentAppliesTo::insertRow(const QString& documentId, const QString& vesselTypeId,
                                  const QString& vesselId)
{
    const QString now = DocumentSql::nowUtc();

    QSqlQuery insert(m_database);
    insert.prepare(QStringLiteral(
        "INSERT INTO document_applies_to"
        " (id, document_id, vessel_type_id, vessel_id,"
        "  created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES (?, ?, ?, ?, ?, ?, ?, ?, 0, ?, 1)"));
    insert.addBindValue(QUuid::createUuid().toString(QUuid::WithoutBraces));
    insert.addBindValue(documentId);
    insert.addBindValue(DocumentSql::nullableText(vesselTypeId));
    insert.addBindValue(DocumentSql::nullableText(vesselId));
    insert.addBindValue(now);
    insert.addBindValue(DocumentSql::systemUser());
    insert.addBindValue(now);
    insert.addBindValue(DocumentSql::systemUser());
    insert.addBindValue(m_nodeId);

    if (!insert.exec()) {
        m_errorString = QStringLiteral("Could not save which vessels this applies to:\n%1")
                            .arg(insert.lastError().text());
        return false;
    }
    return true;
}

bool DocumentAppliesTo::replace(const QString& documentId, const QStringList& typeIds,
                                const QStringList& vesselIds)
{
    m_errorString.clear();

    // **Soft deleted, not deleted** (CLAUDE.md §6.4): the row has to
    // replicate as a removal to the other side of a future sync, and a row
    // that is simply gone replicates as nothing.
    QSqlQuery clear(m_database);
    clear.prepare(QStringLiteral("UPDATE document_applies_to SET"
                                 "  is_deleted = 1, updated_at = ?, updated_by = ?,"
                                 "  revision = revision + 1"
                                 " WHERE document_id = ? AND is_deleted = 0"));
    clear.addBindValue(DocumentSql::nowUtc());
    clear.addBindValue(DocumentSql::systemUser());
    clear.addBindValue(documentId);

    if (!clear.exec()) {
        m_errorString = QStringLiteral("Could not clear which vessels this applies to:\n%1")
                            .arg(clear.lastError().text());
        return false;
    }

    for (const QString& typeId : typeIds) {
        if (!insertRow(documentId, typeId, QString())) {
            return false;
        }
    }
    for (const QString& vesselId : vesselIds) {
        if (!insertRow(documentId, QString(), vesselId)) {
            return false;
        }
    }
    return true;
}

QString DocumentAppliesTo::errorString() const
{
    return m_errorString;
}
