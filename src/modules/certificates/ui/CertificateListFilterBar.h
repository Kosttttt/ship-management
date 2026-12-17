#pragma once

#include "modules/certificates/service/CertificateListCriteria.h"

#include <QEvent>
#include <Qt>
#include <QWidget>

class QComboBox;
class QLineEdit;
class QTimer;
class QToolButton;

// **The row above the certificate table: search, Status, Document, Sort by**
// (certificate-updates-spec.md §1 and §2).
//
// Its own class, which §2 asks for by name and `CLAUDE.md` §9 would require
// anyway: `CertificateListWidget.cpp` was already the largest file in the
// module, and §9 of the spec says this round must not make it bigger.
//
// The seam is a real one. Everything here is about four controls and nothing
// here decides anything: what the controls mean is
// `CertificateListCriteria`, and what matches is `CertificateListRows` and
// `CertificateSearch`, both a layer down. This class turns clicks and
// keystrokes into a criteria struct and says "ask again".
class CertificateListFilterBar : public QWidget
{
    Q_OBJECT

public:
    explicit CertificateListFilterBar(QWidget* parent = nullptr);

    // The three criteria this bar owns. The category is left at its default,
    // because the tab bar owns that one and the screen fills it in.
    CertificateListCriteria criteria() const;

    CertificateStatusFilter status() const;

    // Picks or un-picks ⚠ Needs attention. Returns true when that actually
    // changed the selection — the screen uses it to avoid reloading twice,
    // the same way CertificateCategoryTabs::selectAllWithoutSignal() does.
    bool setStatus(CertificateStatusFilter status);

    // §2: the attention line's View button "clears the search and sets
    // Document to All". Without that it can land on an empty table, which
    // looks like the alert was wrong.
    void clearSearchAndDocument();

    // What the "Clear filters" link in the empty table does: search, Status
    // and Document back to their defaults. Sort is left alone, because sort
    // hides nothing.
    void clearFilters();

    // Ctrl+F, and the empty state's own focus. Selects what is there, so
    // typing replaces it.
    void focusSearch();

    // Follows a header click, so the drop-down shows the sort the table is
    // actually in (§2). Emits nothing: the table is already sorted.
    void followSort(int column, Qt::SortOrder order);

signals:
    // Search, Status or Document changed, so the rows have to be rebuilt.
    // The search is debounced before this fires (§1).
    void criteriaChanged();

    // Sort by, or the direction button. The screen passes it to the table,
    // which is what saves it through TableHeaderSettings (§2).
    void sortRequested(int column, Qt::SortOrder order);

protected:
    // §1: Esc in the search box clears it. QLineEdit does not do that by
    // itself, and the clear button alone needs the mouse.
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void requestSort();
    void applyDefaultDirectionFor(int comboIndex);

    QLineEdit*   m_search      = nullptr;
    QComboBox*   m_status      = nullptr;
    QComboBox*   m_document    = nullptr;
    QComboBox*   m_sort        = nullptr;
    QToolButton* m_direction   = nullptr;

    // §1: "filters as you type, with a short delay (about 150 ms) so a
    // 200-row vessel doesn't rebuild on every key."
    QTimer* m_searchDelay = nullptr;

    // Set while a control is being changed from code, so that following the
    // table's own sort or clearing the filters does not report a change back
    // as though the user had made it.
    bool m_quiet = false;
};
