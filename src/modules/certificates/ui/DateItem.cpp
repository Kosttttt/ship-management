#include "modules/certificates/ui/DateItem.h"

#include "core/HouseDate.h"
#include "modules/certificates/ui/BlankSorting.h"

DateItem::DateItem(const QDate& date)
    : QTableWidgetItem(HouseDate::text(date))
{
    setData(kDateRole, date);
}

DateItem::DateItem(const QDate& date, const QString& label)
    : QTableWidgetItem(label)
{
    setData(kDateRole, date);
}

bool DateItem::operator<(const QTableWidgetItem& other) const
{
    const QDate mine  = data(kDateRole).toDate();
    const QDate their = other.data(kDateRole).toDate();

    // A blank cell goes to the bottom whichever way the column is sorted
    // (certificate-updates-spec.md §11 item 3). It used to sort first, which
    // meant that reversing the Expiry column brought a screenful of
    // "does not expire" rows to the top and pushed the certificate expiring
    // next week off the screen.
    if (mine.isValid() != their.isValid()) {
        return BlankSorting::blankLast(*this, !mine.isValid());
    }
    if (!mine.isValid()) {
        return false; // two blank cells are equal
    }
    return mine < their;
}
