#include "modules/documents/ui/DocumentRevisionRows.h"

#include "core/HouseDate.h"
#include "modules/documents/domain/DocumentRevisionLine.h"

#include <QCoreApplication>
#include <QHeaderView>
#include <QTableWidget>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentRevisionRows", text);
}

} // namespace

QString DocumentRevisionRows::date(const QDateTime& utc)
{
    return HouseDate::text(utc.toLocalTime().date());
}

void DocumentRevisionRows::fill(QTableWidget* table, const Entries& entries, bool manualSpace)
{
    QStringList headers{translated("Rev")};
    if (manualSpace) {
        headers.append(translated("Manual rev"));
    }
    headers << translated("Date") << translated("By") << translated("Status")
            << translated("Note");

    table->clear();
    table->setColumnCount(headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->setRowCount(int(entries.size()));

    for (int row = 0; row < entries.size(); ++row) {
        const DocumentPageRevision& revision = entries.at(row).revision;

        int column = 0;
        table->setItem(row, column++, new QTableWidgetItem(QString::number(revision.number)));
        if (manualSpace) {
            // **Rev 0 is a revision** (document-control-register-spec.md §6):
            // the cell is empty only when there is genuinely no manual
            // revision behind this page, not when its number happens to be
            // zero. Reading it as "nothing" left the first revision of every
            // document created from that step on with a blank cell where its
            // revision should be.
            const std::optional<int>& manual = entries.at(row).manualNumber;
            table->setItem(row, column++,
                           new QTableWidgetItem(manual.has_value()
                                                    ? DocumentRevisionLine::label(*manual)
                                                    : QString()));
        }
        table->setItem(row, column++, new QTableWidgetItem(date(revision.publishedAtUtc)));
        table->setItem(row, column++, new QTableWidgetItem(revision.createdBy));

        // document-control-register-spec.md §3.3, §3.4: a revision is either
        // Current — the latest, which is row 0 — or superseded, and an older
        // one says by which. Marked in words rather than left to the reader
        // to work out from the order: an auditor looking at a printed history
        // has no order to work from.
        table->setItem(row, column++, new QTableWidgetItem(statusOf(entries, row, manualSpace)));

        table->setItem(row, column++, new QTableWidgetItem(entries.at(row).shownNote()));
    }

    table->horizontalHeader()->setStretchLastSection(true);
    table->resizeColumnsToContents();
    if (!entries.isEmpty()) {
        table->selectRow(0); // the revision in force, which is what a reader wants first
    }
}

QString DocumentRevisionRows::statusOf(const Entries& entries, int row, bool manualSpace)
{
    if (row <= 0 || entries.isEmpty()) {
        return translated("Current");
    }

    // The current revision is row 0, whatever its number; its effective date
    // when it has one, and the day it was published otherwise (§3.4).
    const DocumentHistoryReader::PageHistoryEntry& current = entries.first();
    const int number = manualSpace && current.manualNumber.has_value()
                           ? *current.manualNumber
                           : current.revision.number;
    const QDate when = current.revision.effectiveDate.isValid()
                           ? current.revision.effectiveDate
                           : current.revision.publishedAtUtc.toLocalTime().date();
    return DocumentRevisionLine::supersededBy(number, when);
}

QString DocumentRevisionRows::describe(const DocumentHistoryReader::PageHistoryEntry& entry,
                                       bool manualSpace)
{
    // "Rev 8" in a manual, "Rev 3" of the page in a collection — the number
    // the reader of that space recognises.
    const int number = manualSpace && entry.manualNumber.has_value() ? *entry.manualNumber
                                                                     : entry.revision.number;
    return translated("%1 (%2)")
        .arg(DocumentRevisionLine::label(number), date(entry.revision.publishedAtUtc));
}
