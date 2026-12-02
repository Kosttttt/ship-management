#include "modules/documents/data/DocumentSearchQuery.h"

#include "modules/documents/data/DocumentSpaceRepository.h"

#include <QHash>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

namespace {

// §2.1: fewer than two characters finds nothing rather than everything.
constexpr int kMinimumQueryLength = 2;

// How much of the page to show around a match, in characters.
constexpr int kExtractRadius = 60;

// A few words either side of the first match, so a result says why it is a
// result.
QString extractAround(const QString& text, const QStringList& terms)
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

// "?, ?, ?" for an IN clause of n values.
QString placeholders(int count)
{
    QStringList marks;
    for (int index = 0; index < count; ++index) {
        marks.append(QStringLiteral("?"));
    }
    return marks.join(QStringLiteral(", "));
}

// "(x LIKE ? OR y LIKE ?) AND (…)" — one pair per word, because every word
// must appear (§2.2).
QString allWordsCondition(const QString& expression, int termCount)
{
    QStringList conditions;
    for (int index = 0; index < termCount; ++index) {
        conditions.append(expression);
    }
    return conditions.join(QStringLiteral(" AND "));
}

void bindLikeTerms(QSqlQuery& query, const QStringList& terms, int fieldsPerTerm)
{
    for (const QString& term : terms) {
        const QString like = QStringLiteral("%%%1%%").arg(term);
        for (int field = 0; field < fieldsPerTerm; ++field) {
            query.addBindValue(like);
        }
    }
}

} // namespace

DocumentSearchQuery::DocumentSearchQuery(QSqlDatabase&            database,
                                         DocumentSpaceRepository& spaces)
    : m_database(database)
    , m_spaces(spaces)
{
}

QStringList DocumentSearchQuery::termsOf(const QString& text)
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

bool DocumentSearchQuery::visibleSpaceIds(QStringList* spaceIds)
{
    spaceIds->clear();

    QList<DocumentSpace> spaces;
    if (!m_spaces.list(&spaces)) {
        m_errorString = m_spaces.errorString();
        return false;
    }
    for (const DocumentSpace& space : spaces) {
        spaceIds->append(space.id);
    }
    return true;
}

bool DocumentSearchQuery::matchPageText(const QStringList& terms, const QStringList& spaceIds,
                                        QList<Hit>* hits)
{
    // Each word as a prefix, so "drill" finds drills and drilling (§2.2).
    QStringList matchTerms;
    for (const QString& term : terms) {
        matchTerms.append(QStringLiteral("\"%1\"*").arg(term));
    }

    QSqlQuery query(m_database);
    // Only the **latest** published revision of each page is searched (§2.2):
    // finding a page by a sentence it no longer contains would be worse than
    // not finding it.
    query.prepare(QStringLiteral(
                      "SELECT document_revision_text.page_id, p.space_id, r.title,"
                      "       p.draft_title, r.plain_text"
                      " FROM document_revision_text"
                      "  JOIN document_page_revision r"
                      "    ON r.id = document_revision_text.page_revision_id"
                      "   AND r.is_deleted = 0"
                      "  JOIN document_page p ON p.id = r.page_id AND p.is_deleted = 0"
                      " WHERE document_revision_text MATCH ?"
                      "   AND r.number = (SELECT MAX(number) FROM document_page_revision"
                      "                    WHERE page_id = r.page_id AND is_deleted = 0)"
                      "   AND p.space_id IN (%1)")
                      .arg(placeholders(spaceIds.size())));
    query.addBindValue(matchTerms.join(QStringLiteral(" AND ")));
    for (const QString& spaceId : spaceIds) {
        query.addBindValue(spaceId);
    }

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not search the pages:\n%1").arg(query.lastError().text());
        return false;
    }

    while (query.next()) {
        Hit hit;
        hit.kind    = Hit::Kind::Page;
        hit.pageId  = query.value(0).toString();
        hit.spaceId = query.value(1).toString();
        // The title as the reader sees it: the draft's when there is one.
        hit.title   = query.value(3).toString().isEmpty() ? query.value(2).toString()
                                                          : query.value(3).toString();
        hit.extract = extractAround(query.value(4).toString(), terms);
        hits->append(hit);
    }
    return true;
}

bool DocumentSearchQuery::matchTitles(const QStringList& terms, const QStringList& spaceIds,
                                      QList<Hit>* hits)
{
    QSqlQuery query(m_database);
    // Matched directly, because a title changes whenever somebody types
    // (§2.2: all pages, drafts included). SQLite's LIKE is case-insensitive
    // for ASCII, which is what this program's titles are; a title in another
    // alphabet would want exact case, and that is a limit worth knowing
    // rather than a bug to chase.
    query.prepare(
        QStringLiteral("SELECT p.id, p.space_id, p.draft_title, r.title, r.plain_text"
                       " FROM document_page p"
                       "  LEFT JOIN document_page_revision r"
                       "    ON r.page_id = p.id AND r.is_deleted = 0"
                       "   AND r.number = (SELECT MAX(number) FROM document_page_revision"
                       "                    WHERE page_id = p.id AND is_deleted = 0)"
                       " WHERE p.is_deleted = 0 AND p.space_id IN (%1) AND %2")
            .arg(placeholders(spaceIds.size()),
                 allWordsCondition(
                     QStringLiteral("(p.draft_title LIKE ? OR COALESCE(r.title, '') LIKE ?)"),
                     terms.size())));
    for (const QString& spaceId : spaceIds) {
        query.addBindValue(spaceId);
    }
    bindLikeTerms(query, terms, 2);

    if (!query.exec()) {
        m_errorString =
            QStringLiteral("Could not search the titles:\n%1").arg(query.lastError().text());
        return false;
    }

    while (query.next()) {
        Hit hit;
        hit.kind    = Hit::Kind::Page;
        hit.pageId  = query.value(0).toString();
        hit.spaceId = query.value(1).toString();
        hit.title   = query.value(2).toString().isEmpty() ? query.value(3).toString()
                                                          : query.value(2).toString();
        hit.extract = extractAround(query.value(4).toString(), terms);
        hits->append(hit);
    }
    return true;
}

bool DocumentSearchQuery::matchAttachments(const QStringList& terms,
                                           const QStringList& spaceIds, QList<Hit>* hits)
{
    QSqlQuery query(m_database);
    query.prepare(
        QStringLiteral("SELECT a.name, a.page_id, p.space_id, a.description"
                       " FROM document_attachment a"
                       "  JOIN document_page p ON p.id = a.page_id AND p.is_deleted = 0"
                       " WHERE a.is_deleted = 0 AND p.space_id IN (%1) AND %2"
                       " ORDER BY a.name COLLATE NOCASE")
            .arg(placeholders(spaceIds.size()),
                 allWordsCondition(
                     QStringLiteral("(a.name LIKE ? OR COALESCE(a.description, '') LIKE ?)"),
                     terms.size())));
    for (const QString& spaceId : spaceIds) {
        query.addBindValue(spaceId);
    }
    bindLikeTerms(query, terms, 2);

    if (!query.exec()) {
        m_errorString = QStringLiteral("Could not search the attachments:\n%1")
                            .arg(query.lastError().text());
        return false;
    }

    while (query.next()) {
        Hit hit;
        hit.kind    = Hit::Kind::Attachment;
        hit.title   = query.value(0).toString();
        hit.pageId  = query.value(1).toString();
        hit.spaceId = query.value(2).toString();
        hit.extract = query.value(3).toString();
        hits->append(hit);
    }
    return true;
}

bool DocumentSearchQuery::run(const QString& text, QList<Hit>* hits)
{
    m_errorString.clear();
    hits->clear();

    const QStringList terms = termsOf(text);
    if (terms.join(QString()).size() < kMinimumQueryLength) {
        return true; // too short to mean anything (§2.1)
    }

    QStringList spaceIds;
    if (!visibleSpaceIds(&spaceIds)) {
        return false;
    }
    if (spaceIds.isEmpty()) {
        return true; // nothing visible here, so nothing to find
    }

    QList<Hit> byText;
    QList<Hit> byTitle;
    QList<Hit> attachments;
    if (!matchPageText(terms, spaceIds, &byText) || !matchTitles(terms, spaceIds, &byTitle)
        || !matchAttachments(terms, spaceIds, &attachments)) {
        return false;
    }

    // A page found both ways appears once, and keeps the extract from its
    // text — which says more than its title repeated back.
    QStringList already;
    for (const Hit& hit : byText) {
        hits->append(hit);
        already.append(hit.pageId);
    }
    for (const Hit& hit : byTitle) {
        if (!already.contains(hit.pageId)) {
            hits->append(hit);
        }
    }
    hits->append(attachments);
    return true;
}

QString DocumentSearchQuery::errorString() const
{
    return m_errorString;
}
