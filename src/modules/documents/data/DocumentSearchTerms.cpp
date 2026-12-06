#include "modules/documents/data/DocumentSearchTerms.h"

#include <QSqlQuery>

namespace {

// How much of the page to show around a match, in characters.
constexpr int kExtractRadius = 60;

} // namespace

QStringList DocumentSearchTerms::wordsOf(const QString& text)
{
    QStringList terms;
    QString     current;

    for (const QChar character : text) {
        if (character.isLetterOrNumber()) {
            current.append(character);
            continue;
        }
        if (!current.isEmpty()) {
            terms.append(current);
            current.clear();
        }
    }
    if (!current.isEmpty()) {
        terms.append(current);
    }
    return terms;
}

QString DocumentSearchTerms::extractAround(const QString& text, const QStringList& terms)
{
    int at = -1;
    for (const QString& term : terms) {
        const int found = text.indexOf(term, 0, Qt::CaseInsensitive);
        if (found >= 0 && (at < 0 || found < at)) {
            at = found;
        }
    }
    if (at < 0) {
        return QString();
    }

    const int from   = qMax(0, at - kExtractRadius);
    const int length = qMin(text.size() - from, kExtractRadius * 2);

    QString extract = text.mid(from, length).simplified();
    if (from > 0) {
        extract.prepend(QStringLiteral("…"));
    }
    if (from + length < text.size()) {
        extract.append(QStringLiteral("…"));
    }
    return extract;
}

QString DocumentSearchTerms::placeholders(int count)
{
    QStringList marks;
    for (int index = 0; index < count; ++index) {
        marks.append(QStringLiteral("?"));
    }
    return marks.join(QStringLiteral(", "));
}

QString DocumentSearchTerms::allWordsCondition(const QString& expression, int termCount)
{
    QStringList conditions;
    for (int index = 0; index < termCount; ++index) {
        conditions.append(expression);
    }
    return conditions.join(QStringLiteral(" AND "));
}

void DocumentSearchTerms::bindLikeTerms(QSqlQuery& query, const QStringList& terms,
                                        int fieldsPerTerm)
{
    for (const QString& term : terms) {
        const QString like = QStringLiteral("%%%1%%").arg(term);
        for (int field = 0; field < fieldsPerTerm; ++field) {
            query.addBindValue(like);
        }
    }
}
