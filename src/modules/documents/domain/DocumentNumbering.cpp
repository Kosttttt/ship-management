#include "modules/documents/domain/DocumentNumbering.h"

#include <QStringList>

namespace {

// The children of each parent, in the order they were given. The repository
// already returns them ordered by position within a parent, so grouping is
// all that is needed — and doing it this way means a page with an unknown
// parent falls into the top-level group rather than vanishing.
QString numberFor(const QString& parentNumber, int oneBasedIndex)
{
    return parentNumber.isEmpty()
               ? QString::number(oneBasedIndex)
               : QStringLiteral("%1.%2").arg(parentNumber).arg(oneBasedIndex);
}

} // namespace

QHash<QString, QString> DocumentNumbering::forPages(const QList<DocumentPage>& pages,
                                                    SpaceKind                  kind)
{
    QHash<QString, QString> numbers;

    // §4: "Collections are not numbered"; a File document has no pages.
    if (kind != SpaceKind::Manual) {
        return numbers;
    }

    // Which ids are actually present, so a child whose parent was not loaded
    // is numbered at the top level instead of being left out.
    QHash<QString, bool> present;
    for (const DocumentPage& page : pages) {
        present.insert(page.id, true);
    }

    // How many children each parent has had numbered so far. The empty key is
    // the top level.
    QHash<QString, int> counts;

    // One pass is enough **because parents come before their children** in
    // the order the repository returns, which is the order the tree draws. A
    // child seen before its parent would get no number, so that case is
    // handled by falling back to the top level rather than by sorting: the
    // alternative is a second pass that would have to guess an order anyway.
    for (const DocumentPage& page : pages) {
        const bool parentIsHere = !page.parentId.isEmpty() && present.value(page.parentId, false);
        const QString parentKey = parentIsHere ? page.parentId : QString();
        const QString parentNumber = parentIsHere ? numbers.value(page.parentId) : QString();

        const int index = ++counts[parentKey];
        numbers.insert(page.id, numberFor(parentNumber, index));
    }
    return numbers;
}

QString DocumentNumbering::forPage(const QList<DocumentPage>& pages, SpaceKind kind,
                                   const QString& pageId)
{
    return forPages(pages, kind).value(pageId);
}

QString DocumentNumbering::titleWithNumber(const QString& number, const QString& title)
{
    if (number.isEmpty()) {
        return title;
    }
    if (title.isEmpty()) {
        return number;
    }
    return QStringLiteral("%1 %2").arg(number, title);
}

QStringList DocumentNumbering::forHeadings(const QString&     pageNumber,
                                           const QList<int>&  headingLevels)
{
    QStringList numbers;

    // The count at each depth below the page. Index 0 is a Heading 1, index 1
    // a Heading 2, index 2 a Heading 3.
    QList<int> counters;

    for (int level : headingLevels) {
        // A level outside 1–3 is not a heading the style drop-down can set;
        // it gets no number rather than corrupting the counters.
        if (level < 1 || level > 3) {
            numbers.append(QString());
            continue;
        }

        while (counters.size() < level) {
            counters.append(0);
        }

        // Going back up a level restarts the deeper ones: a Heading 2 after
        // 2.1.1.1 is 2.1.2.1 and not 2.1.2.2.
        while (counters.size() > level) {
            counters.removeLast();
        }
        ++counters[level - 1];

        // A level that was skipped — a Heading 3 with no Heading 2 above it —
        // has never been counted and would read as a zero. It reads as the
        // first of its level instead, because "2.1.1.0.1" is not a number
        // anybody would accept in a manual.
        for (int depth = 0; depth < counters.size(); ++depth) {
            if (counters[depth] == 0) {
                counters[depth] = 1;
            }
        }

        QStringList parts;
        if (!pageNumber.isEmpty()) {
            parts.append(pageNumber);
        }
        for (int count : counters) {
            parts.append(QString::number(count));
        }
        numbers.append(parts.join(QChar('.')));
    }
    return numbers;
}
