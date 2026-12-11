#include "widgets/HouseDateEdit.h"

#include "core/HouseDate.h"

#include <QDateEdit>

void HouseDateEdit::apply(QDateEdit* edit)
{
    if (edit == nullptr) {
        return;
    }
    // Both, and in this order. The locale is what decides the month name;
    // the format alone left the editor spelling December in whatever
    // language the machine was set to.
    edit->setLocale(HouseDate::locale());
    edit->setDisplayFormat(HouseDate::dateFormat());
}
