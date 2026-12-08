#include "core/LookupReferences.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

LookupReferences& LookupReferences::shared()
{
    static LookupReferences registry;
    return registry;
}

LookupReferences::LookupReferences()
{
    // Core's own: a vessel's type (migration 017).
    declare(QStringLiteral("vessel"), QStringLiteral("vessel_type_id"));
}

void LookupReferences::declare(const QString& table, const QString& column)
{
    for (const Column& already : m_columns) {
        if (already.table == table && already.column == column) {
            return;
        }
    }
    m_columns.append(Column{table, column});
}

bool LookupReferences::isInUse(QSqlDatabase& database, const QString& itemId, bool* inUse)
{
    m_errorString.clear();
    *inUse = false;

    if (itemId.isEmpty()) {
        return true;
    }

    for (const Column& column : m_columns) {
        // The table and column names come from declare(), which is only ever
        // called with literals in this project's own code — never from
        // anything a user typed. The id is bound.
        QSqlQuery query(database);
        query.prepare(QStringLiteral("SELECT 1 FROM %1 WHERE %2 = :id LIMIT 1")
                          .arg(column.table, column.column));
        query.bindValue(QStringLiteral(":id"), itemId);

        if (!query.exec()) {
            m_errorString = query.lastError().text();
            return false;
        }
        if (query.next()) {
            *inUse = true;
            return true;
        }
    }
    return true;
}
