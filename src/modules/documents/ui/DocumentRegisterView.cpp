#include "modules/documents/ui/DocumentRegisterView.h"

#include "modules/documents/ui/DocumentRegisterFilter.h"
#include "modules/documents/ui/DocumentRegisterModel.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableView>
#include <QVBoxLayout>

namespace {

// The first entry of each drop-down: no filter at all. An empty data value is
// what the filter reads as "any", so the words can be translated without the
// filter noticing.
void addAnyEntry(QComboBox* box, const QString& text)
{
    box->addItem(text, QString());
}

} // namespace

DocumentRegisterView::DocumentRegisterView(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("documentRegisterView"));

    m_model  = new DocumentRegisterModel(this);
    m_filter = new DocumentRegisterFilter(this);
    m_filter->setSourceModel(m_model);

    m_heading = new QLabel(this);
    m_heading->setObjectName(QStringLiteral("registerHeading"));
    QFont headingFont = m_heading->font();
    headingFont.setBold(true);
    m_heading->setFont(headingFont);

    // §3.7's filter row. The text box first, because it is the one somebody
    // reaches for when they already know the number they are looking for.
    m_text = new QLineEdit(this);
    m_text->setObjectName(QStringLiteral("registerSearchEdit"));
    m_text->setClearButtonEnabled(true);
    m_text->setPlaceholderText(tr("Number or title"));

    m_kind = new QComboBox(this);
    m_kind->setObjectName(QStringLiteral("registerKindFilter"));

    m_owner = new QComboBox(this);
    m_owner->setObjectName(QStringLiteral("registerOwnerFilter"));

    m_status = new QComboBox(this);
    m_status->setObjectName(QStringLiteral("registerStatusFilter"));

    m_review = new QComboBox(this);
    m_review->setObjectName(QStringLiteral("registerReviewFilter"));
    m_review->addItem(tr("Any review date"), static_cast<int>(DocumentRegisterFilter::ReviewFilter::All));
    m_review->addItem(tr("Review due or overdue"),
                      static_cast<int>(DocumentRegisterFilter::ReviewFilter::DueOrOverdue));
    m_review->addItem(tr("Review overdue"),
                      static_cast<int>(DocumentRegisterFilter::ReviewFilter::Overdue));

    m_export = new QPushButton(tr("Export CSV…"), this);
    m_export->setObjectName(QStringLiteral("registerExportButton"));

    m_table = new QTableView(this);
    m_table->setObjectName(QStringLiteral("registerTable"));
    m_table->setModel(m_filter);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setSortingEnabled(true);
    m_table->sortByColumn(DocumentRegisterModel::Number, Qt::AscendingOrder);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_table->horizontalHeader()->setSectionResizeMode(DocumentRegisterModel::Title,
                                                      QHeaderView::Stretch);

    auto* filters = new QHBoxLayout;
    filters->addWidget(m_text, 1);
    filters->addWidget(m_kind);
    filters->addWidget(m_owner);
    filters->addWidget(m_status);
    filters->addWidget(m_review);

    auto* layout = new QVBoxLayout(this);
    auto* top    = new QHBoxLayout;
    top->addWidget(m_heading, 1);
    top->addWidget(m_export);
    layout->addLayout(top);
    layout->addLayout(filters);
    layout->addWidget(m_table, 1);

    connect(m_text, &QLineEdit::textChanged, this, [this] { applyFilters(); });
    connect(m_kind, &QComboBox::currentIndexChanged, this, [this] { applyFilters(); });
    connect(m_owner, &QComboBox::currentIndexChanged, this, [this] { applyFilters(); });
    connect(m_status, &QComboBox::currentIndexChanged, this, [this] { applyFilters(); });
    connect(m_review, &QComboBox::currentIndexChanged, this, [this] { applyFilters(); });
    connect(m_export, &QPushButton::clicked, this, &DocumentRegisterView::exportRequested);

    connect(m_table, &QTableView::doubleClicked, this, [this](const QModelIndex& index) {
        const QString id =
            index.data(DocumentRegisterModel::DocumentIdRole).toString();
        if (!id.isEmpty()) {
            emit documentChosen(id);
        }
    });

    refillChoices();
}

QAbstractItemModel* DocumentRegisterView::shownModel() const
{
    return m_filter;
}

void DocumentRegisterView::refresh(const QString& libraryName)
{
    m_heading->setText(libraryName.isEmpty()
                           ? tr("Document register")
                           : tr("Document register — %1").arg(libraryName));
    refillChoices();
    applyFilters();
    m_table->resizeColumnsToContents();
    m_table->horizontalHeader()->setSectionResizeMode(DocumentRegisterModel::Title,
                                                      QHeaderView::Stretch);
}

void DocumentRegisterView::refillChoices()
{
    // The choices are whatever is actually in the table — a department nobody
    // has used is not offered, and one that has just been renamed is offered
    // under its new name, because there is nowhere else for the old one to
    // come from.
    struct Filler {
        QComboBox* box;
        int        role;
        QString    anyText;
    };
    const Filler fillers[] = {
        {m_kind, DocumentRegisterModel::KindRole, tr("Any kind")},
        {m_owner, DocumentRegisterModel::OwnerRole, tr("Any department")},
        {m_status, DocumentRegisterModel::StatusRole, tr("Any status")},
    };

    for (const Filler& filler : fillers) {
        const QString chosen = filler.box->currentData().toString();

        QStringList values;
        for (int row = 0; row < m_model->rowCount(); ++row) {
            const QString value =
                m_model->data(m_model->index(row, 0), filler.role).toString();
            if (!value.isEmpty() && !values.contains(value)) {
                values.append(value);
            }
        }
        values.sort(Qt::CaseInsensitive);

        // Rebuilt without the index change being heard as a filter change,
        // or every reload would clear the filter somebody had just set.
        const QSignalBlocker blocker(filler.box);
        filler.box->clear();
        addAnyEntry(filler.box, filler.anyText);
        for (const QString& value : values) {
            filler.box->addItem(value, value);
        }

        const int previous = filler.box->findData(chosen);
        filler.box->setCurrentIndex(previous >= 0 ? previous : 0);
    }
}

void DocumentRegisterView::applyFilters()
{
    m_filter->setText(m_text->text());
    m_filter->setKind(m_kind->currentData().toString());
    m_filter->setOwner(m_owner->currentData().toString());
    m_filter->setStatus(m_status->currentData().toString());
    m_filter->setReview(static_cast<DocumentRegisterFilter::ReviewFilter>(
        m_review->currentData().toInt()));
}

// step4-followups-spec.md §6. The drop-down is moved rather than the proxy
// set behind its back, so the filter row shows what the table is showing —
// and the reader can widen it again by changing the same box.
void DocumentRegisterView::showReviewsDue()
{
    const int index = m_review->findData(
        static_cast<int>(DocumentRegisterFilter::ReviewFilter::DueOrOverdue));
    if (index >= 0) {
        m_review->setCurrentIndex(index); // which applies the filters itself
    }
}
