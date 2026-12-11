#include "core/LookupItemWrites.h"

#include <QDateTime>
#include <QMetaType>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace {

// No user system exists yet (CLAUDE.md §11), so writes are attributed to
// SYSTEM — the precedent every repository in this project follows.
const QString kSystemUser = QStringLiteral("SYSTEM");

QString nowUtc()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate); // CLAUDE.md §6.2
}

} // namespace

LookupItemWrites::LookupItemWrites(QSqlDatabase& database)
    : m_database(database)
{
}

QString LookupItemWrites::errorString() const
{
    return m_errorString;
}

bool LookupItemWrites::nextPosition(const QString& listKey, int* position)
{
    m_errorString.clear();

    QSqlQuery last(m_database);
    last.prepare(QStringLiteral(
        "SELECT COALESCE(MAX(position), -1) + 1 FROM lookup_item WHERE list_key = ?"));
    last.addBindValue(listKey);
    if (!last.exec() || !last.next()) {
        m_errorString =
            QStringLiteral("Could not read the list:\n%1").arg(last.lastError().text());
        return false;
    }
    if (position != nullptr) {
        *position = last.value(0).toInt();
    }
    return true;
}

bool LookupItemWrites::insert(const QString& listKey, const QString& name, int position,
                              const QString& nodeId, QString* newId)
{
    m_errorString.clear();

    const QString id  = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString now = nowUtc();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "INSERT INTO lookup_item"
        " (id, list_key, name, position, retired_at,"
        "  created_at, created_by, updated_at, updated_by, is_deleted, origin_node, revision)"
        " VALUES (?, ?, ?, ?, NULL, ?, ?, ?, ?, 0, ?, 1)"));
    query.addBindValue(id);
    query.addBindValue(listKey);
    query.addBindValue(name.trimmed());
    query.addBindValue(position);
    query.addBindValue(now);
    query.addBindValue(kSystemUser);
    query.addBindValue(now);
    query.addBindValue(kSystemUser);
    query.addBindValue(nodeId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not write the entry:\n%1").arg(query.lastError().text());
        return false;
    }

    if (newId != nullptr) {
        *newId = id;
    }
    return true;
}

bool LookupItemWrites::runUpdate(const QString& setClause, const QList<QVariant>& values,
                                 const QString& itemId, const QString& whatFailed)
{
    m_errorString.clear();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE lookup_item SET %1, updated_at = ?, updated_by = ?,"
                                 " revision = revision + 1 WHERE id = ? AND is_deleted = 0")
                      .arg(setClause));
    for (const QVariant& value : values) {
        query.addBindValue(value);
    }
    query.addBindValue(nowUtc());
    query.addBindValue(kSystemUser);
    query.addBindValue(itemId);

    if (!query.exec()) {
        m_errorString = QStringLiteral("%1:\n%2").arg(whatFailed, query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        m_errorString = QStringLiteral("That entry no longer exists.");
        return false;
    }
    return true;
}

bool LookupItemWrites::rename(const QString& itemId, const QString& name)
{
    return runUpdate(QStringLiteral("name = ?"), {name.trimmed()}, itemId,
                     QStringLiteral("Could not rename the entry"));
}

bool LookupItemWrites::setRetired(const QString& itemId, bool retired)
{
    // NULL rather than an empty string, so "in use" is one value and not two
    // (CLAUDE.md §6: "not entered" and "deliberately blank" must not drift).
    const QVariant when =
        retired ? QVariant(nowUtc()) : QVariant(QMetaType(QMetaType::QString));
    return runUpdate(QStringLiteral("retired_at = ?"), {when}, itemId,
                     QStringLiteral("Could not change the entry"));
}

bool LookupItemWrites::softDelete(const QString& itemId)
{
    return runUpdate(QStringLiteral("is_deleted = 1"), {}, itemId,
                     QStringLiteral("Could not delete the entry"));
}
