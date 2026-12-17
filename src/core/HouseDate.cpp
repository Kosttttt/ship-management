#include "core/HouseDate.h"

#include <QDate>
#include <QDateTime>
#include <QLocale>

namespace {

// The one place in the application allowed to spell a date pattern out.
// tst_HouseDateFormat reads the source to keep it that way.
const QString kDate     = QStringLiteral("dd MMM yyyy");
const QString kDateTime = QStringLiteral("dd MMM yyyy HH:mm");

// The entry format (certificate-updates-spec.md §4). All digits, day first,
// so a date can be typed straight through: 16122026.
const QString kEntry = QStringLiteral("dd/MM/yyyy");

} // namespace

QString HouseDate::dateFormat()
{
    return kDate;
}

QString HouseDate::dateTimeFormat()
{
    return kDateTime;
}

QString HouseDate::entryFormat()
{
    return kEntry;
}

QLocale HouseDate::locale()
{
    // QLocale::c(), not QLocale::English: the C locale is fixed for good,
    // while a named language can have its abbreviations changed by an ICU
    // update underneath us. What is wanted here is "Jan"…"Dec", unchanging.
    return QLocale::c();
}

QString HouseDate::text(const QDate& date)
{
    return date.isValid() ? locale().toString(date, kDate) : QString();
}

QString HouseDate::text(const QDateTime& when)
{
    return when.isValid() ? locale().toString(when, kDateTime) : QString();
}
