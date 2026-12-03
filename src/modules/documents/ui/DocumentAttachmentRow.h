#pragma once

#include "modules/documents/domain/DocumentAttachment.h"

#include <QList>
#include <QString>
#include <QStringList>

class QTableWidget;

// How the Attachments list looks: its columns, and one row per file
// (document-attachments-search-spec.md §1.1, §1.2).
//
// Split from DocumentAttachmentPanel for size when
// document-library-spec.md §5 made that panel a column of its own and gave it
// a remembered fold (CLAUDE.md §9). The same cut DocumentTreeRow is: the
// panel knows which files there are and which is selected; this knows what
// each one should look like.
//
// It decides nothing. What is *new*, a *new version* or *to be removed* is
// DocumentAttachment::change()'s answer, and a file on its way out is struck
// through here because that is a drawing choice — exactly as a page withdrawn
// from a manual is struck through in the tree.
namespace DocumentAttachmentRow {

// The column headings, in order, so the table and the rows cannot disagree
// about which column is which.
QStringList headings();
int         columnCount();

// Fills the table with the draft set, re-selecting `keepSelected` if it is
// still there — so a reload does not move the reader's place.
void fill(QTableWidget* table, const QList<DocumentAttachment>& attachments,
          const QString& keepSelected);

// The id of the file on a given row, or empty. Read from the first column's
// data, which fill() put there.
QString idOfRow(const QTableWidget* table, int row);

} // namespace DocumentAttachmentRow
