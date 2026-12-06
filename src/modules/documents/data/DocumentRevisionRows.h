#pragma once

#include "modules/documents/domain/DocumentPage.h"

#include <QString>

class QSqlQuery;

// **Which columns make a revision, and how a row becomes one** — in one
// place, for every query in the repository layer that reads one
// (CLAUDE.md §4 rule 2 keeps the SQL here; this keeps it from being written
// twice).
//
// It exists because of a defect it would have prevented. The revision line
// of document-control-register-spec.md §3.2 — change type and effective date
// — was added to the publisher and to one reader, and the page-history reader
// went on selecting the columns it had always selected. The result was a
// revision that knew when it took effect in the register and did not in
// History, from the same database, on the same screen. A column added here
// is added to every read of a revision at once.
//
// Free functions rather than a class: there is no state, and nothing to own.
namespace DocumentRevisionRows {

// The page-revision columns, aliased `r`, in the order pageFrom() reads
// them. A query may select more after them — a joined space revision, the
// page's own space — and those start at index 11.
QString pageColumns();

DocumentPageRevision pageFrom(const QSqlQuery& query);

// The index of the first column a query may add after pageColumns().
constexpr int kAfterPageColumns = 11;

// The whole-manual revision columns, unaliased, in the order spaceFrom()
// reads them.
QString spaceColumns();

DocumentSpaceRevision spaceFrom(const QSqlQuery& query);

} // namespace DocumentRevisionRows
