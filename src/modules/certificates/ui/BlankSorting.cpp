#include "modules/certificates/ui/BlankSorting.h"

#include <QHeaderView>
#include <QTableWidget>

namespace BlankSorting {

bool blankLast(const QTableWidgetItem& item, bool mineIsBlank)
{
    bool descending = false;
    if (const QTableWidget* table = item.tableWidget()) {
        descending = table->horizontalHeader()->sortIndicatorOrder() == Qt::DescendingOrder;
    }

    // Ascending: Qt puts the "smaller" item first, so a blank must look
    // larger — this item being the blank one means it is NOT smaller.
    // Descending: Qt reverses the answer, so a blank must look smaller
    // instead. One line, two opposite answers, which is the whole reason this
    // function has to know the direction.
    return descending ? mineIsBlank : !mineIsBlank;
}

} // namespace BlankSorting
