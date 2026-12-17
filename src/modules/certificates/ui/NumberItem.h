#pragma once

#include <QTableWidgetItem>

// A table cell holding a whole number, or nothing at all.
//
// The same pattern as DateItem next door, for the Days left column
// (certificate-updates-spec.md §11 item 3). The number is stored as a number,
// so the column sorts numerically rather than putting "-7" after "10"; and a
// cell with no number in it stays at the bottom whichever way the column is
// sorted, which is what BlankSorting is for.
//
// A blank here means "there is nothing to count to" — a certificate that does
// not expire and has no extension running. A bare 0 would read as "due
// today", which is a different and much more alarming fact.
class NumberItem : public QTableWidgetItem
{
public:
    // Constructed blank; setNumber() fills it in. Two steps rather than an
    // optional argument, because the caller already has an `if` deciding
    // whether there is a number at all.
    NumberItem();

    void setNumber(int value);

    bool operator<(const QTableWidgetItem& other) const override;

private:
    static bool isBlank(const QTableWidgetItem& item);
};
