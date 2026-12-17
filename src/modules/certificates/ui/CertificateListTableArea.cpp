#include "modules/certificates/ui/CertificateListTableArea.h"

#include "modules/certificates/ui/CertificateRowRenderer.h"
#include "modules/certificates/ui/TableHeaderSettings.h"

#include <QHeaderView>
#include <QLabel>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

// Laid out by CertificateRowRenderer, which declares them — this class only
// labels, sizes and sorts them (housekeeping-round-spec §3.1).
using Column = CertificateColumn;

constexpr int kColumnCount = kCertificateColumnCount;

// usability-fixes §1: the widths a user sees before they drag anything, in
// Column order. Name is deliberately far wider than the rest - it is the one
// column that routinely holds something long ("International Oil Pollution
// Prevention Certificate"), and the old equal-share Stretch mode is exactly
// what clipped it. Expiry Date is the second widest because an active
// short-term extension writes a date plus a suffix into that one cell.
//
// Starting points, not settings: whatever the user drags these to is what
// they get next time (TableHeaderSettings).
constexpr int kDefaultColumnWidths[kColumnCount] = {
    64,  // No.
    320, // Name
    104, // Issue Date
    124, // Status
    176, // Expiry Date
    104, // Survey From
    104, // Survey To
    80,  // Days Left
    84,  // Document
    104  // Attached
};

// Which page of the stack is showing.
enum class Page {
    Table = 0,
    Empty = 1
};

} // namespace

CertificateListTableArea::CertificateListTableArea(QWidget* parent)
    : QWidget(parent)
{
    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("certificateTable"));
    m_table->setColumnCount(kColumnCount);
    m_table->setHorizontalHeaderLabels({tr("No."), tr("Name"), tr("Issue Date"), tr("Status"),
                                        tr("Expiry Date"), tr("Survey From"), tr("Survey To"),
                                        tr("Days Left"), tr("Document"), tr("Attached")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    // usability-fixes §2: ordinary Ctrl/Shift-click multi-select, so a batch
    // of certificates entered by mistake can be cleaned up from inside the
    // application. Only Delete acts on more than one; every other action
    // stays single-certificate, which CertificateListActions enforces by
    // treating "more than one selected" as no selection at all.
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers); // edited via the dialog
    m_table->verticalHeader()->setVisible(false);
    m_table->setSortingEnabled(true);
    // usability-fixes §1: Interactive, not Stretch or ResizeToContents. Both
    // of those actively disable dragging a column border, and Stretch divides
    // the width equally regardless of what a column holds, which clipped long
    // certificate names with no way to see the rest.
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    // The last column absorbs whatever width is left over, so widening the
    // window does not leave dead space to the right of it.
    m_table->horizontalHeader()->setStretchLastSection(true);

    for (int column = 0; column < kColumnCount; ++column) {
        m_table->horizontalHeader()->resizeSection(column, kDefaultColumnWidths[column]);
    }

    // The reference number is the whole point of the field, so it is the sort
    // a user gets without choosing anything (certificate-crud-spec §8.2).
    m_table->sortByColumn(static_cast<int>(Column::ListNumber), Qt::AscendingOrder);

    // Last, so a returning user's own layout wins over the defaults just set
    // (§1). Saving starts only after restoring, or restoring would fire the
    // header's own signals and write a half-applied layout straight back.
    //
    // A layout saved before this round was for nine columns and is refused by
    // QHeaderView, which leaves the defaults above in place: one run with the
    // starting widths is the price of the new "Attached" column.
    m_headerSettings = new TableHeaderSettings(
        m_table->horizontalHeader(), QStringLiteral("ui/certificateList/headerState"), this);
    m_headerSettings->restore();
    m_headerSettings->startSaving();

    // §2: "When nothing matches, the table area shows 'No certificates match.
    // Clear filters' … It must never be a blank grid." A blank grid says
    // "this vessel has nothing", which is a different fact and a worrying one.
    m_empty = new QLabel(this);
    m_empty->setObjectName(QStringLiteral("noMatchesLabel"));
    m_empty->setText(tr("No certificates match. <a href=\"clear\">Clear filters</a>"));
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setWordWrap(true);
    m_empty->setTextInteractionFlags(Qt::TextBrowserInteraction);

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("certificateTableStack"));
    m_stack->insertWidget(static_cast<int>(Page::Table), m_table);
    m_stack->insertWidget(static_cast<int>(Page::Empty), m_empty);

    m_counts = new QLabel(this);
    m_counts->setObjectName(QStringLiteral("showingCountLabel"));
    m_counts->setEnabled(false); // renders as secondary text

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_stack);
    layout->addWidget(m_counts);

    connect(m_empty, &QLabel::linkActivated, this,
            [this] { emit clearFiltersRequested(); });
}

QTableWidget* CertificateListTableArea::table() const
{
    return m_table;
}

void CertificateListTableArea::showResult(int shown, int total, bool narrowed)
{
    // The message belongs to the filters, not to an empty vessel: a vessel
    // with no certificates at all should read as itself, and does, because
    // nothing is narrowing.
    const bool nothingMatched = shown == 0 && narrowed;
    m_stack->setCurrentIndex(
        static_cast<int>(nothingMatched ? Page::Empty : Page::Table));

    if (narrowed) {
        m_counts->setText(tr("Showing %1 of %2").arg(shown).arg(total));
    } else {
        m_counts->clear();
    }
}
