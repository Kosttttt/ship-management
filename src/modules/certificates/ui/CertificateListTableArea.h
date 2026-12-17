#pragma once

#include <QWidget>

class QLabel;
class QStackedWidget;
class QTableWidget;
class TableHeaderSettings;

// **The part of the certificate screen that shows the rows**: the table, its
// columns, the widths it remembers, the message when nothing matches, and the
// "Showing 12 of 87" line under it (certificate-updates-spec.md §2).
//
// Lifted out of `CertificateListWidget`, whose constructor held eighty lines
// of column labels, starting widths and header settings before this round
// added three more things to the same place. §9 of the spec says that file
// must not grow; `CLAUDE.md` §9 says to split a busy screen along a real
// seam. This is one: everything here is about the area below the filters, and
// none of it decides what the rows are.
//
// A QWidget rather than a plain helper object, because it genuinely is a
// piece of the screen — the table and the "nothing matches" message occupy
// the same space and swap, which is a layout, not a setting.
class CertificateListTableArea : public QWidget
{
    Q_OBJECT

public:
    explicit CertificateListTableArea(QWidget* parent = nullptr);

    // The table itself. The screen fills it, sorts it and reads the clicked
    // cell out of it; this class owns what its columns are.
    QTableWidget* table() const;

    // What to show after a reload. `shown` is how many rows went in, `total`
    // how many the vessel holds in the open category, and `narrowed` whether
    // any of the filters is actually narrowing — §2 wants the count line only
    // then, and a category that is simply empty is already explained by its
    // own tab reading "(0)".
    void showResult(int shown, int total, bool narrowed);

signals:
    // The "Clear filters" link in the empty message. A link rather than a
    // button because it belongs inside the sentence that explains it.
    void clearFiltersRequested();

private:
    QStackedWidget* m_stack   = nullptr;
    QTableWidget*   m_table   = nullptr;
    QLabel*         m_empty   = nullptr;
    QLabel*         m_counts  = nullptr;

    // Remembers the column widths the user drags, under its own QSettings key
    // (certificate-list-usability-fixes.md §1).
    TableHeaderSettings* m_headerSettings = nullptr;
};
