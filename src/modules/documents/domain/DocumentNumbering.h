#pragma once

#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"

#include <QHash>
#include <QList>
#include <QString>

// **Section numbers, computed and never stored**
// (documents-editor-redesign-spec.md §4).
//
// A Manual's sections are numbered by their position — 1, 2, 3 — and a
// subsection of 2 is 2.1, 2.2. A Collection's pages are not numbered at all:
// circulars and forms carry their own references in their titles.
//
// **Why computed** (`CLAUDE.md` §6.7): a stored number goes stale the moment
// a section moves or one is inserted above it. The follow-ups round wrote
// "1 General" into a new manual's first section title, which was already
// wrong as soon as a section was added before it — §4 replaces that with
// this.
//
// Plain C++ and no Qt widgets, no SQL (`CLAUDE.md` §4.1): the tree, the page
// header, the breadcrumbs, the outline, the register's table of contents and
// search results all need the same numbers, and each of them asking the
// database would be five chances to disagree.
namespace DocumentNumbering {

// The number for every page of one document, keyed by page id. Empty for a
// Collection or a File document.
//
// `pages` is expected in the order the repository returns them — parents
// before children, each level by `position` — which is the order the tree
// draws. Pages whose parent is not in the list are treated as top level, so
// a partially loaded tree still numbers what it has rather than nothing.
QHash<QString, QString> forPages(const QList<DocumentPage>& pages, SpaceKind kind);

// One page's number, for the callers that have a page rather than a
// document. Empty when the document is not a Manual.
QString forPage(const QList<DocumentPage>& pages, SpaceKind kind, const QString& pageId);

// "2.1 Responsibilities" — the number and the title, with a space between,
// and just the title when there is no number. One place for the joining, so
// the tree and the breadcrumb cannot space it differently.
QString titleWithNumber(const QString& number, const QString& title);

// **The headings inside a page** (§4): they continue from the page's own
// number, so in section 2.1 a Heading 1 is 2.1.1 and a Heading 2 under it is
// 2.1.1.1.
//
// `headingLevels` is the levels of the page's headings in the order they
// appear — 1, 2 or 3, as the editor's style drop-down sets them. The answer
// is one number per heading, in the same order.
//
// Taking levels rather than HTML keeps this a pure function of the structure:
// what counts as a heading is the editor's business and is tested there, and
// this is the arithmetic, which is what goes wrong.
QStringList forHeadings(const QString& pageNumber, const QList<int>& headingLevels);

} // namespace DocumentNumbering
