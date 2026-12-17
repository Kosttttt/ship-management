#include "modules/certificates/ui/NumberItem.h"

#include "modules/certificates/ui/BlankSorting.h"

NumberItem::NumberItem() = default;

void NumberItem::setNumber(int value)
{
    setData(Qt::DisplayRole, value);
}

bool NumberItem::isBlank(const QTableWidgetItem& item)
{
    // An empty cell is one whose display value is not a number: either
    // nothing was ever set, or a different kind of item is being compared
    // against. canConvert() on the variant itself, rather than a type test,
    // because the display role is where QTableWidget keeps both.
    const QVariant value = item.data(Qt::DisplayRole);
    return !value.isValid() || value.toString().isEmpty();
}

bool NumberItem::operator<(const QTableWidgetItem& other) const
{
    const bool mineBlank  = isBlank(*this);
    const bool theirBlank = isBlank(other);

    if (mineBlank != theirBlank) {
        return BlankSorting::blankLast(*this, mineBlank);
    }
    if (mineBlank) {
        return false; // two blanks are equal
    }
    return data(Qt::DisplayRole).toInt() < other.data(Qt::DisplayRole).toInt();
}
