#include "core/LookupItemOrder.h"

#include "core/TransactionScope.h"

#include <QDateTime>
#include <QSqlDatabase>
#include <QSqlError>
#include <QList>
#include <QPair>
#include <QSqlQuery>

namespace {

const QString kSystemUser = QStringLiteral("SYSTEM");

QString nowUtc()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate); // CLAUDE.md §6.2
}

} // namespace

LookupItemOrder::LookupItemOrder(QSqlDatabase& database)
    : m_database(database)
{
}

QString LookupItemOrder::errorString() const
{
    return m_errorString;
}

bool LookupItemOrder::move(const QString& itemId, bool up)
{
    m_errorString.clear();

    // The row being moved, and which list it is in.
    QSqlQuery mine(m_database);
    mine.prepare(QStringLiteral(
        "SELECT list_key, position FROM lookup_item WHERE id = ? AND is_deleted = 0"));
    mine.addBindValue(itemId);
    if (!mine.exec()) {
        m_errorString =
            QStringLiteral("Could not read the entry:\n%1").arg(mine.lastError().text());
        return false;
    }
    if (!mine.next()) {
        m_errorString = QStringLiteral("That entry no longer exists.");
        return false;
    }
    const QString listKey  = mine.value(0).toString();
    const int     position = mine.value(1).toInt();

    // **The nearest neighbour on that side, by position**, rather than
    // "position - 1": positions are an order, not a count, and two entries
    // added in the same second could share one. Asking for the nearest row
    // works whatever the numbers are.
    QSqlQuery neighbour(m_database);
    neighbour.prepare(
        up ? QStringLiteral("SELECT id, position FROM lookup_item"
                            " WHERE list_key = ? AND is_deleted = 0 AND position < ?"
                            " ORDER BY position DESC LIMIT 1")
           : QStringLiteral("SELECT id, position FROM lookup_item"
                            " WHERE list_key = ? AND is_deleted = 0 AND position > ?"
                            " ORDER BY position ASC LIMIT 1"));
    neighbour.addBindValue(listKey);
    neighbour.addBindValue(position);
    if (!neighbour.exec()) {
        m_errorString =
            QStringLiteral("Could not read the list:\n%1").arg(neighbour.lastError().text());
        return false;
    }
    if (!neighbour.next()) {
        return true; // already at that end, which is not a failure
    }

    const QString otherId       = neighbour.value(0).toString();
    const int     otherPosition = neighbour.value(1).toInt();

    // Both rows or neither: a half-swap would leave two entries claiming one
    // place in the order.
    TransactionScope transaction(m_database);
    if (!transaction.isOpen()) {
        m_errorString = QStringLiteral("Could not start writing:\n%1")
                            .arg(m_database.lastError().text());
        return false;
    }

    const QString now = nowUtc();
    const QList<QPair<QString, int>> writes{{itemId, otherPosition}, {otherId, position}};

    for (const QPair<QString, int>& write : writes) {
        QSqlQuery update(m_database);
        update.prepare(QStringLiteral(
            "UPDATE lookup_item SET position = ?, updated_at = ?, updated_by = ?,"
            " revision = revision + 1 WHERE id = ?"));
        update.addBindValue(write.second);
        update.addBindValue(now);
        update.addBindValue(kSystemUser);
        update.addBindValue(write.first);

        if (!update.exec()) {
            m_errorString =
                QStringLiteral("Could not reorder the list:\n%1").arg(update.lastError().text());
            return false;
        }
    }

    if (!transaction.commit()) {
        m_errorString = QStringLiteral("Could not finish reordering the list:\n%1")
                            .arg(m_database.lastError().text());
        return false;
    }
    return true;
}
