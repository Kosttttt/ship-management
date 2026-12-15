#pragma once

#include "modules/documents/data/DocumentHistoryReader.h"

#include <QDateTime>
#include <QList>
#include <QString>

class QTableWidget;

// **How one page's published revisions read in a list** — the columns, the
// Superseded wording and the label a comparison uses
// (document-history-spec.md §2, document-control-register-spec.md §3.3,
// §3.4).
//
// Lifted out of DocumentHistoryDialog when hosting §1's Earlier drafts group
// took that file to 317 lines (CLAUDE.md §9). It is the piece that came away
// whole: the dialog keeps the list and the selection, because the selection
// is what its buttons are greyed from, and this knows nothing but how a row
// is worded.
//
// Static, because it holds nothing: give it the rows and it fills the table.
class DocumentRevisionRows
{
public:
    using Entries = QList<DocumentHistoryReader::PageHistoryEntry>;

    // Fills the table, headers and all, and selects the revision in force.
    // `manualSpace` adds the "Manual rev" column, which a Collection space
    // has nothing to put in.
    static void fill(QTableWidget* table, const Entries& entries, bool manualSpace);

    // "Rev 8 (12 Nov 2026)" — the number the reader of that space
    // recognises, for the lists a comparison offers.
    static QString describe(const DocumentHistoryReader::PageHistoryEntry& entry,
                            bool                                          manualSpace);

    // "Current" for the latest revision, "Superseded by Rev N · date" for
    // every older one. `row` indexes `entries`, newest first.
    static QString statusOf(const Entries& entries, int row, bool manualSpace);

    // Stored UTC, shown local (CLAUDE.md §6.2). Here because every column
    // above wants the same spelling of a date.
    static QString date(const QDateTime& utc);
};
