#include "modules/certificates/ui/CertificateListFilterBar.h"

#include "modules/certificates/service/CertificateSearch.h"
#include "modules/certificates/ui/CertificateRowRenderer.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QShortcut>
#include <QTimer>
#include <QToolButton>

namespace {

using Column = CertificateColumn;

constexpr int kSearchDelayMs = 150;

// What one entry of the Sort by drop-down is: the words, the column it sorts,
// and which direction is the useful one to start in (§2).
//
// "The default directions are the useful ones: Days left and Expiry
// ascending (soonest first), Attached on descending (newest first)." A
// certificate list is read to find what needs doing, so the soonest deadline
// belongs at the top; a document is looked up because it has just been
// attached, so the newest belongs at the top.
struct SortChoice {
    const char*    label;
    Column         column;
    Qt::SortOrder  order;
};

const SortChoice kSortChoices[] = {
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "No."), Column::ListNumber,
     Qt::AscendingOrder},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Name"), Column::Name, Qt::AscendingOrder},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Issue date"), Column::IssueDate,
     Qt::AscendingOrder},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Expiry date"), Column::Expiry,
     Qt::AscendingOrder},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Days left"), Column::DaysLeft,
     Qt::AscendingOrder},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Status"), Column::Status,
     Qt::AscendingOrder},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Attached on"), Column::Attached,
     Qt::DescendingOrder}};

// §2's Status table, in its order. The words are the ones the spec uses.
struct StatusChoice {
    const char*             label;
    CertificateStatusFilter value;
};

const StatusChoice kStatusChoices[] = {
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "All certificates"),
     CertificateStatusFilter::All},
    // The warning sign is written as an escape so this source file stays pure
    // ASCII and cannot be damaged by a tool that re-saves it in another
    // encoding — the same precaution CertificateRowRenderer takes with the
    // paperclip.
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "⚠ Needs attention"),
     CertificateStatusFilter::NeedsAttention},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Expired"), CertificateStatusFilter::Expired},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Expiring soon"),
     CertificateStatusFilter::ExpiringSoon},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Survey overdue"),
     CertificateStatusFilter::SurveyOverdue},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Survey window open"),
     CertificateStatusFilter::SurveyWindowOpen},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Survey due soon"),
     CertificateStatusFilter::SurveyDueSoon},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Short-term extension"),
     CertificateStatusFilter::ShortTermExtension},
    {QT_TRANSLATE_NOOP("CertificateListFilterBar", "Does not expire"),
     CertificateStatusFilter::DoesNotExpire}};

} // namespace

CertificateListFilterBar::CertificateListFilterBar(QWidget* parent)
    : QWidget(parent)
{
    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("certificateSearchBox"));
    m_search->setPlaceholderText(tr("Search No., name, number, issuer, notes…"));
    m_search->setClearButtonEnabled(true);
    // §1: three of the seven searched fields are not columns, so a row that
    // matched on one of them would otherwise look like a bug. The list comes
    // from the matcher itself, so what a reader is told and what is actually
    // searched cannot drift apart.
    m_search->setToolTip(tr("Searches %1.")
                             .arg(CertificateSearch::fieldNames().join(QStringLiteral(", "))));

    m_status = new QComboBox(this);
    m_status->setObjectName(QStringLiteral("statusFilterCombo"));
    for (const StatusChoice& choice : kStatusChoices) {
        m_status->addItem(tr(choice.label), static_cast<int>(choice.value));
    }

    m_document = new QComboBox(this);
    m_document->setObjectName(QStringLiteral("documentFilterCombo"));
    m_document->addItem(tr("All"), static_cast<int>(CertificateDocumentFilter::All));
    m_document->addItem(tr("With document"),
                        static_cast<int>(CertificateDocumentFilter::WithDocument));
    m_document->addItem(tr("Without document"),
                        static_cast<int>(CertificateDocumentFilter::WithoutDocument));

    m_sort = new QComboBox(this);
    m_sort->setObjectName(QStringLiteral("sortByCombo"));
    for (const SortChoice& choice : kSortChoices) {
        m_sort->addItem(tr(choice.label), static_cast<int>(choice.column));
    }

    m_direction = new QToolButton(this);
    m_direction->setObjectName(QStringLiteral("sortDirectionButton"));
    m_direction->setCheckable(true); // checked means descending
    m_direction->setToolTip(tr("Reverse the sort order"));
    m_direction->setText(QStringLiteral("↑"));

    m_searchDelay = new QTimer(this);
    m_searchDelay->setSingleShot(true);
    m_searchDelay->setInterval(kSearchDelayMs);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_search, /*stretch=*/1);
    layout->addWidget(new QLabel(tr("Status:"), this));
    layout->addWidget(m_status);
    layout->addWidget(new QLabel(tr("Document:"), this));
    layout->addWidget(m_document);
    layout->addWidget(new QLabel(tr("Sort by:"), this));
    layout->addWidget(m_sort);
    layout->addWidget(m_direction);

    connect(m_search, &QLineEdit::textChanged, this, [this] {
        if (!m_quiet) {
            m_searchDelay->start();
        }
    });
    connect(m_searchDelay, &QTimer::timeout, this, &CertificateListFilterBar::criteriaChanged);

    for (QComboBox* combo : {m_status, m_document}) {
        connect(combo, &QComboBox::currentIndexChanged, this, [this] {
            if (!m_quiet) {
                emit criteriaChanged();
            }
        });
    }

    connect(m_sort, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_quiet) {
            return;
        }
        // Picking a different field starts in that field's own useful
        // direction rather than keeping whatever the last one was.
        applyDefaultDirectionFor(index);
        requestSort();
    });
    connect(m_direction, &QToolButton::toggled, this, [this] {
        m_direction->setText(m_direction->isChecked() ? QStringLiteral("↓")
                                                      : QStringLiteral("↑"));
        if (!m_quiet) {
            requestSort();
        }
    });

    // §1: Ctrl+F puts the cursor in the box. The shortcut goes on the parent
    // screen rather than on this bar, with WidgetWithChildren scope, so that
    // it answers wherever the focus is on the certificates screen — usually
    // the table — and stays silent on every other module's screen. Scoped to
    // the bar it would only work once the cursor was already in it, which is
    // the one case nobody needs a shortcut for.
    QWidget* const scope = parent != nullptr ? parent : this;
    auto*          findShortcut = new QShortcut(QKeySequence::Find, scope);
    findShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(findShortcut, &QShortcut::activated, this,
            &CertificateListFilterBar::focusSearch);


    // §1: Esc in the box clears it. QLineEdit does not do this by itself, and
    // a clear button alone needs the mouse.
    m_search->installEventFilter(this);
}

bool CertificateListFilterBar::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_search && event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Escape && !m_search->text().isEmpty()) {
            m_search->clear(); // its own textChanged starts the delay
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

CertificateListCriteria CertificateListFilterBar::criteria() const
{
    CertificateListCriteria criteria;
    criteria.status =
        static_cast<CertificateStatusFilter>(m_status->currentData().toInt());
    criteria.document =
        static_cast<CertificateDocumentFilter>(m_document->currentData().toInt());
    criteria.searchText = m_search->text();
    return criteria;
}

CertificateStatusFilter CertificateListFilterBar::status() const
{
    return static_cast<CertificateStatusFilter>(m_status->currentData().toInt());
}

bool CertificateListFilterBar::setStatus(CertificateStatusFilter status)
{
    const int index = m_status->findData(static_cast<int>(status));
    if (index < 0 || index == m_status->currentIndex()) {
        return false;
    }
    m_status->setCurrentIndex(index); // its own signal reports the change
    return true;
}

void CertificateListFilterBar::clearSearchAndDocument()
{
    // Quietly: the caller is about to reload for its own reasons, and two
    // reloads of the same list is work for nothing.
    m_quiet = true;
    m_search->clear();
    m_document->setCurrentIndex(m_document->findData(
        static_cast<int>(CertificateDocumentFilter::All)));
    m_quiet = false;
}

void CertificateListFilterBar::clearFilters()
{
    m_quiet = true;
    m_search->clear();
    m_status->setCurrentIndex(m_status->findData(static_cast<int>(CertificateStatusFilter::All)));
    m_document->setCurrentIndex(
        m_document->findData(static_cast<int>(CertificateDocumentFilter::All)));
    m_quiet = false;
    emit criteriaChanged();
}

void CertificateListFilterBar::focusSearch()
{
    m_search->setFocus(Qt::ShortcutFocusReason);
    m_search->selectAll();
}

void CertificateListFilterBar::followSort(int column, Qt::SortOrder order)
{
    const int index = m_sort->findData(column);
    m_quiet = true;
    if (index >= 0) {
        m_sort->setCurrentIndex(index);
    }
    m_direction->setChecked(order == Qt::DescendingOrder);
    m_direction->setText(order == Qt::DescendingOrder ? QStringLiteral("↓")
                                                      : QStringLiteral("↑"));
    m_quiet = false;
}

void CertificateListFilterBar::applyDefaultDirectionFor(int comboIndex)
{
    if (comboIndex < 0 || comboIndex >= static_cast<int>(std::size(kSortChoices))) {
        return;
    }
    const Qt::SortOrder wanted = kSortChoices[comboIndex].order;
    m_quiet                    = true;
    m_direction->setChecked(wanted == Qt::DescendingOrder);
    m_direction->setText(wanted == Qt::DescendingOrder ? QStringLiteral("↓")
                                                       : QStringLiteral("↑"));
    m_quiet = false;
}

void CertificateListFilterBar::requestSort()
{
    emit sortRequested(m_sort->currentData().toInt(),
                       m_direction->isChecked() ? Qt::DescendingOrder : Qt::AscendingOrder);
}
