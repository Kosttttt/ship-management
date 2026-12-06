#include "modules/documents/domain/DocumentRevisionLine.h"

namespace {

// The same spelling the certificates module uses for a date on screen, so one
// application does not show "15 Mar 2027" on one page and "2027-03-15" on the
// next.
const QString kDateFormat = QStringLiteral("dd MMM yyyy");

// The separator §3.2 writes the line with.
const QString kDot = QStringLiteral(" · ");

} // namespace

QString DocumentRevisionLine::label(int number)
{
    return QStringLiteral("Rev %1").arg(number);
}

QString DocumentRevisionLine::effectivePhrase(const QDate& effective, const QDate& today)
{
    if (!effective.isValid()) {
        return QString();
    }
    const QString when = effective.toString(kDateFormat);

    // "takes effect" while the day has not come. The distinction matters to
    // anybody reading a manual on board: it says this revision is not the one
    // to work to yet.
    if (today.isValid() && effective > today) {
        return QStringLiteral("takes effect %1").arg(when);
    }
    return QStringLiteral("effective %1").arg(when);
}

QString DocumentRevisionLine::full(int number, const QString& changeTypeName,
                                   const QDate& effective, const QDate& today)
{
    QString line = label(number);
    if (!changeTypeName.isEmpty()) {
        line += kDot + changeTypeName;
    }
    const QString phrase = effectivePhrase(effective, today);
    if (!phrase.isEmpty()) {
        line += kDot + phrase;
    }
    return line;
}

QString DocumentRevisionLine::fullOrPublished(int number, const QString& changeTypeName,
                                             const QDate&     effective,
                                             const QDateTime& publishedAtUtc,
                                             const QDate&     today)
{
    QString line = full(number, changeTypeName, effective, today);
    if (!effective.isValid() && publishedAtUtc.isValid()) {
        line += kDot + publishedAtUtc.toLocalTime().toString(kDateFormat);
    }
    return line;
}

QString DocumentRevisionLine::supersededBy(int currentNumber, const QDate& currentDate)
{
    QString mark = QStringLiteral("Superseded by %1").arg(label(currentNumber));
    if (currentDate.isValid()) {
        mark += kDot + currentDate.toString(kDateFormat);
    }
    return mark;
}

QString DocumentRevisionLine::supersededBanner(int currentNumber)
{
    return QStringLiteral("SUPERSEDED — this is not the current revision. Current: %1.")
        .arg(label(currentNumber));
}

QString DocumentRevisionLine::supersededFileName(const QString& fileName)
{
    const QString suffix = QStringLiteral("-SUPERSEDED");

    // The **last** dot, and only when something follows it, so that
    // "rev.2.plan.pdf" keeps its extension and ".hidden" is not treated as
    // one long extension.
    const int dot = fileName.lastIndexOf(QLatin1Char('.'));
    if (dot <= 0 || dot == fileName.size() - 1) {
        return fileName + suffix;
    }
    return fileName.left(dot) + suffix + fileName.mid(dot);
}
