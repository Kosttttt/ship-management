#pragma once

#include <QString>

class QSqlDatabase;

// Moving one entry of an editable list up or down
// (document-control-register-spec.md §4).
//
// Split out of LookupItemRepository, which reached CLAUDE.md §9's ~300 lines
// with it inside. It is the one write there that touches **two rows at once**
// and needs a transaction, so it is also the one piece that reads as a thing
// of its own rather than as another UPDATE.
//
// It holds SQL for `lookup_item` and is used only by that repository, which
// is what §9 allows for a helper in the repository layer.
class LookupItemOrder
{
public:
    explicit LookupItemOrder(QSqlDatabase& database);

    // Swaps the entry's position with its neighbour's, so the list reads the
    // way the office wants it offered. `up` false moves it down. An entry
    // already at the end it is being moved towards is left where it is and
    // reported as success: there is nothing wrong with pressing Up on the
    // first row.
    //
    // Retired entries are counted as neighbours, because they are still in
    // the list the editor shows (§4) and skipping them would make Up and
    // Down jump.
    bool move(const QString& itemId, bool up);

    QString errorString() const;

private:
    QSqlDatabase& m_database;
    QString       m_errorString;
};
