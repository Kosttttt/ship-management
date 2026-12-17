#pragma once

class QTableWidgetItem;

// **Where a blank cell belongs when a column is sorted.**
//
// certificate-updates-spec.md §11 item 3: sorting by Expiry date or by Days
// left, in either direction, must leave the blank cells at the bottom. A
// blank in Expiry means "does not expire" and a blank in Days left means
// "nothing to count to" — neither is a small value or a large one, so neither
// belongs at the top in either direction.
//
// QTableWidget sorts through QTableWidgetItem::operator< and then *reverses*
// the result for a descending sort, so a comparison that does not know which
// way the column is sorted cannot keep anything at one end. This is the one
// piece that looks the direction up, so DateItem and NumberItem do not each
// have to.
namespace BlankSorting {

// The answer operator< must give when exactly one of the two cells is blank.
// `mineIsBlank` says which one: true when the item doing the comparing is the
// blank one.
//
// An item that is not in a table yet — one just constructed, before
// setItem() — is treated as ascending, which is QTableWidget's own default.
bool blankLast(const QTableWidgetItem& item, bool mineIsBlank);

} // namespace BlankSorting
