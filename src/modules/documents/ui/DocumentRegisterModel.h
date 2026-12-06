#pragma once

#include "modules/documents/data/DocumentRegisterReader.h"

#include <QAbstractTableModel>
#include <QList>

// The register's table (document-control-register-spec.md §3.7):
//
//     No. · Title · Kind · Rev · Effective · Change type · Owner ·
//     Applies to · Next review · Status
//
// A model over rows the reader has already assembled, which is what §8 asks
// for: one repository read, one table, and no decision of its own. It formats
// — "Rev 0", "15 Mar 2027", "Bulk carrier, Oil tanker" — and it colours the
// review column amber and red from the urgency the domain worked out. It does
// not decide what any value should be (CLAUDE.md §4 rule 3).
//
// Sorting is left to a QSortFilterProxyModel over it, which is why every cell
// also answers SortRole with something that sorts properly: a date as a date,
// a revision number as a number, so "Rev 10" does not come before "Rev 2".
class DocumentRegisterModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column {
        Number = 0,
        Title,
        Kind,
        Revision,
        Effective,
        ChangeType,
        Owner,
        AppliesTo,
        NextReview,
        Status,
        ColumnCount
    };

    // What a proxy sorts on, and what the filter reads, without having to
    // parse the text back out of a cell.
    enum Role {
        SortRole = Qt::UserRole + 1,

        // The document's id, so double-clicking a row can open it (§3.7).
        DocumentIdRole,

        // For the filter row: the values it matches on.
        KindRole,
        OwnerRole,
        StatusRole,
        ReviewDueRole
    };

    explicit DocumentRegisterModel(QObject* parent = nullptr);

    void setRows(const QList<DocumentRegisterReader::Row>& rows);

    // Every row as it stands, for the CSV export — which writes what the
    // register shows rather than reading the database a second time (§3.7).
    const QList<DocumentRegisterReader::Row>& rows() const { return m_rows; }

    // The text of one cell, which the CSV export writes and a test reads.
    QString cellText(int row, int column) const;

    static QString headingFor(int column);

    int      rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int      columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;

private:
    QList<DocumentRegisterReader::Row> m_rows;
};
