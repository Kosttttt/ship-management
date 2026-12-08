#include "core/LookupItemRepository.h"

#include "core/InstallationContext.h"
#include "core/LookupReferences.h"

#include <QDateTime>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {

// No user system exists yet (CLAUDE.md §11), so writes are attributed to
// SYSTEM — the precedent every repository in this project follows.
const QString kSystemUser = QStringLiteral("SYSTEM");

QString nowUtc()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate); // CLAUDE.md §6.2
}

// Positional, and read back positionally below.
const QString kColumns = QStringLiteral("id, list_key, name, position, retired_at");

LookupItem itemFromRow(const QSqlQuery& query)
{
    LookupItem item;
    item.id      = query.value(0).toString();
    item.listKey = query.value(1).toString();
    item.name    = query.value(2).toString();
    item.position = query.value(3).toInt();
    // The timestamp itself is never shown: what every screen wants is the
    // question, and asking it in one place keeps the two readings together.
    item.isRetired = !query.value(4).toString().isEmpty();
    return item;
}

} // namespace

LookupItemRepository::LookupItemRepository(QSqlDatabase&              database,
                                           const InstallationContext& installation)
    : m_database(database)
    , m_nodeId(installation.nodeId())
    , m_isOffice(installation.mode() == InstallationMode::Office)
    , m_order(database)
{
}

QString LookupItemRepository::errorString() const
{
    return m_errorString;
}

bool LookupItemRepository::mayEdit()
{
    if (m_isOffice) {
        return true;
    }
    // §4: office only, everywhere. Refused here rather than only in the
    // screen, so a dialog that forgot to grey a button cannot write anyway.
    m_errorString = QStringLiteral(
        "These lists are managed at the office. This installation can read them but not "
        "change them.");
    return false;
}

bool LookupItemRepository::list(const QString& listKey, QList<LookupItem>* items,
                                bool includeRetired)
{
    m_errorString.clear();
    items->clear();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1 FROM lookup_item"
                                 " WHERE list_key = ? AND is_deleted = 0"
                                 "   AND (? = 1 OR retired_at IS NULL)"
                                 " ORDER BY position, name")
                      .arg(kColumns));
    query.addBindValue(listKey);
    query.addBindValue(includeRetired ? 1 : 0);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not read the list:\n%1").arg(query.lastError().text());
        return false;
    }

    while (query.next()) {
        items->append(itemFromRow(query));
    }
    return true;
}

bool LookupItemRepository::namesFor(const QString& listKey, QHash<QString, QString>* names)
{
    names->clear();

    QList<LookupItem> items;
    if (!list(listKey, &items, /*includeRetired=*/true)) {
        return false;
    }
    for (const LookupItem& item : items) {
        names->insert(item.id, item.name);
    }
    return true;
}

// One INSERT, used by both the seed and Add: the two differ only in where
// the position comes from, and two copies of an eleven-column insert is two
// places for a column to go missing.
bool LookupItemRepository::insertItem(const QString& listKey, const QString& name, int position,
                                      QString* newId)
{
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
    query.addBindValue(m_nodeId);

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

bool LookupItemRepository::ensureSeeded(const QString& listKey, const QStringList& defaultNames)
{
    m_errorString.clear();

    if (!m_isOffice) {
        return true; // §4: a ship does not invent the office's lists
    }

    // **Has this list ever had a row?** Retired and even soft-deleted ones
    // count, because an office that retired every default must not get them
    // all back at the next start-up.
    QSqlQuery existing(m_database);
    existing.prepare(QStringLiteral("SELECT COUNT(*) FROM lookup_item WHERE list_key = ?"));
    existing.addBindValue(listKey);
    if (!existing.exec() || !existing.next()) {
        m_errorString = QStringLiteral("Could not check the list:\n%1")
                            .arg(existing.lastError().text());
        return false;
    }
    if (existing.value(0).toInt() > 0) {
        return true;
    }

    int position = 0;
    for (const QString& name : defaultNames) {
        if (!insertItem(listKey, name, position)) {
            return false;
        }
        position += 1;
    }
    return true;
}

bool LookupItemRepository::add(const QString& listKey, const QString& name, QString* newId)
{
    m_errorString.clear();

    if (!mayEdit()) {
        return false;
    }
    if (name.trimmed().isEmpty()) {
        m_errorString = QStringLiteral("An entry needs a name.");
        return false;
    }

    // At the end of the list, retired entries counted, so Add never lands on
    // top of something.
    QSqlQuery last(m_database);
    last.prepare(QStringLiteral(
        "SELECT COALESCE(MAX(position), -1) + 1 FROM lookup_item WHERE list_key = ?"));
    last.addBindValue(listKey);
    if (!last.exec() || !last.next()) {
        m_errorString =
            QStringLiteral("Could not read the list:\n%1").arg(last.lastError().text());
        return false;
    }

    return insertItem(listKey, name, last.value(0).toInt(), newId);
}

bool LookupItemRepository::rename(const QString& itemId, const QString& name)
{
    m_errorString.clear();

    if (!mayEdit()) {
        return false;
    }
    if (name.trimmed().isEmpty()) {
        m_errorString = QStringLiteral("An entry needs a name.");
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "UPDATE lookup_item SET name = ?, updated_at = ?, updated_by = ?,"
        " revision = revision + 1 WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(name.trimmed());
    query.addBindValue(nowUtc());
    query.addBindValue(kSystemUser);
    query.addBindValue(itemId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not rename the entry:\n%1").arg(query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        m_errorString = QStringLiteral("That entry no longer exists.");
        return false;
    }
    return true;
}

bool LookupItemRepository::setRetired(const QString& itemId, bool retired)
{
    m_errorString.clear();

    if (!mayEdit()) {
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "UPDATE lookup_item SET retired_at = ?, updated_at = ?, updated_by = ?,"
        " revision = revision + 1 WHERE id = ? AND is_deleted = 0"));
    // NULL rather than an empty string, so "in use" is one value and not two
    // (CLAUDE.md §6: "not entered" and "deliberately blank" must not drift).
    query.addBindValue(retired ? QVariant(nowUtc())
                               : QVariant(QMetaType(QMetaType::QString)));
    query.addBindValue(nowUtc());
    query.addBindValue(kSystemUser);
    query.addBindValue(itemId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not change the entry:\n%1").arg(query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        m_errorString = QStringLiteral("That entry no longer exists.");
        return false;
    }
    return true;
}

bool LookupItemRepository::move(const QString& itemId, bool up)
{
    m_errorString.clear();

    if (!mayEdit()) {
        return false;
    }

    // Two rows swap places, so it needs a transaction of its own and lives
    // beside this class (CLAUDE.md §9). Its error text is carried out
    // through this one, because callers ask this class for it.
    if (!m_order.move(itemId, up)) {
        m_errorString = m_order.errorString();
        return false;
    }
    return true;
}

bool LookupItemRepository::isInUse(const QString& itemId, bool* inUse)
{
    m_errorString.clear();
    if (!LookupReferences::shared().isInUse(m_database, itemId, inUse)) {
        m_errorString = QStringLiteral("Could not tell whether that entry is in use:\n%1")
                            .arg(LookupReferences::shared().errorString());
        return false;
    }
    return true;
}

bool LookupItemRepository::remove(const QString& itemId)
{
    m_errorString.clear();

    if (!mayEdit()) {
        return false;
    }

    // §9.1: Delete only for an entry nothing refers to. Checked here and not
    // only in the widget that offers the button — a screen that forgot would
    // leave a vessel or a revision naming an entry that is no longer there,
    // and nothing would notice until somebody read the history.
    bool inUse = false;
    if (!isInUse(itemId, &inUse)) {
        return false;
    }
    if (inUse) {
        m_errorString = QStringLiteral(
            "That entry is in use and cannot be deleted. Retire it instead: it stays on"
            " everything that already names it and is no longer offered for a new choice.");
        return false;
    }

    // Soft delete, as everything in this project is (CLAUDE.md §6.4): the
    // deletion has to replicate to the other side.
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "UPDATE lookup_item SET is_deleted = 1, updated_at = ?, updated_by = ?,"
        " revision = revision + 1 WHERE id = ? AND is_deleted = 0"));
    query.addBindValue(nowUtc());
    query.addBindValue(kSystemUser);
    query.addBindValue(itemId);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not delete the entry:\n%1").arg(query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        m_errorString = QStringLiteral("That entry no longer exists.");
        return false;
    }
    return true;
}
