#pragma once

#include <QDate>
#include <QString>
#include <QTableWidgetItem>

// A table cell holding a calendar date: shown the way this screen shows dates,
// sorted the way a date sorts (certificate-attachment-addendum-spec §7 case 9).
//
// The same pattern as ListNumberItem and StatusItem, and for the same reason:
// QTableWidget sorts through QTableWidgetItem::operator<, which compares the
// displayed text. The house format compared as text sorts by the day of the
// month first, so 02 Dec 2026 would come before 11 Jan 2026. Storing the date
// itself alongside the label is what lets the comparison use the date.
//
// An invalid date shows nothing and stays at the bottom of the column
// whichever way it is sorted (certificate-updates-spec.md §11 item 3), which
// is what a cell meaning "does not expire" should do.
class DateItem : public QTableWidgetItem
{
public:
    // The date travels in the item's data so the comparison works against any
    // item, not only another DateItem.
    static constexpr int kDateRole = Qt::UserRole + 4;

    explicit DateItem(const QDate& date);

    // The same cell with words of its own instead of the date: "Does not
    // expire", or an extension date with " — Short Term" after it
    // (certificate-updates-spec.md §2). The label is what a reader sees and
    // the date is what the column sorts by, which is the whole point — sorted
    // as text, "Does not expire" lands between December and February.
    DateItem(const QDate& date, const QString& label);

    bool operator<(const QTableWidgetItem& other) const override;
};
