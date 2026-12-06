#include "modules/documents/ui/DocumentSearchPanel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

constexpr int kSpaceIdRole = Qt::UserRole;
constexpr int kPageIdRole  = Qt::UserRole + 1;

} // namespace

DocumentSearchPanel::DocumentSearchPanel(DocumentSearchQuery& search, QWidget* parent)
    : QWidget(parent)
    , m_search(search)
{
    m_box = new QLineEdit(this);
    m_box->setObjectName(QStringLiteral("documentSearchBox"));
    m_box->setPlaceholderText(tr("Search the documents…"));
    m_box->setClearButtonEnabled(true);
    // §2.2, said plainly: what is searched, and what is not. The reason the
    // text inside attached files is not searched is in the module spec —
    // reading inside a PDF needs a library that cannot be built with this
    // project's Windows compiler.
    m_box->setToolTip(tr("Searches page titles, the text of published pages, and the names "
                         "and descriptions of attached files.\n\n"
                         "It does not search the text inside attached files, and unpublished "
                         "drafts are found by their title only."));

    m_button = new QPushButton(tr("&Search"), this);
    m_button->setObjectName(QStringLiteral("documentSearchButton"));
    m_clear = new QPushButton(tr("&Clear"), this);
    m_clear->setObjectName(QStringLiteral("documentSearchClearButton"));
    m_clear->setVisible(false);

    auto* row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(m_box, 1);
    row->addWidget(m_button);
    row->addWidget(m_clear);

    m_summary = new QLabel(QString(), this);
    m_summary->setObjectName(QStringLiteral("documentSearchSummary"));
    m_summary->setWordWrap(true);
    m_summary->setVisible(false);

    m_results = new QListWidget(this);
    m_results->setObjectName(QStringLiteral("documentSearchResults"));
    m_results->setVisible(false);
    m_results->setWordWrap(true);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(row);
    layout->addWidget(m_summary);
    layout->addWidget(m_results, 1);

    connect(m_button, &QPushButton::clicked, this, &DocumentSearchPanel::runSearch);
    connect(m_box, &QLineEdit::returnPressed, this, &DocumentSearchPanel::runSearch);
    connect(m_clear, &QPushButton::clicked, this, &DocumentSearchPanel::clearResults);

    connect(m_results, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        if (item == nullptr) {
            return;
        }
        emit resultChosen(item->data(kSpaceIdRole).toString(),
                          item->data(kPageIdRole).toString(), m_box->text());
    });
}

void DocumentSearchPanel::setTrailResolver(
    const std::function<QString(const DocumentSearchQuery::Hit&)>& trail)
{
    m_trail = trail;
}

void DocumentSearchPanel::runSearch()
{
    const QString text = m_box->text().trimmed();

    if (!m_search.run(text, &m_hits)) {
        QMessageBox::warning(this, tr("Could not search"), m_search.errorString());
        return;
    }

    m_results->clear();
    for (const DocumentSearchQuery::Hit& hit : m_hits) {
        // "5.2 Fire Drills" over "SMS Manual › Chapter 5", with the matching
        // words underneath — §2.1's shape.
        // document-control-register-spec.md §3.8: "its results show the
        // number before the title" — so a reader scanning the list sees which
        // controlled document each result is part of.
        QString label = hit.documentNumber.isEmpty()
                            ? hit.title
                            : tr("%1 · %2").arg(hit.documentNumber, hit.title);
        if (hit.kind == DocumentSearchQuery::Hit::Kind::Attachment) {
            label = tr("%1  (attachment)").arg(label);
        } else if (hit.kind == DocumentSearchQuery::Hit::Kind::Document) {
            label = tr("%1  (document)").arg(label);
        }

        const QString trail = m_trail ? m_trail(hit) : QString();
        if (!trail.isEmpty()) {
            label += QLatin1Char('\n') + trail;
        }
        if (!hit.extract.isEmpty()) {
            label += QLatin1Char('\n') + hit.extract;
        }

        auto* item = new QListWidgetItem(label, m_results);
        item->setData(kSpaceIdRole, hit.spaceId);
        item->setData(kPageIdRole, hit.pageId);
    }

    if (text.isEmpty()) {
        clearResults();
        return;
    }

    m_summary->setText(m_hits.isEmpty()
                           ? tr("Nothing found for '%1'.").arg(text)
                           : tr("%n result(s) for '%1'.", nullptr, m_hits.size()).arg(text));
    m_summary->setVisible(true);
    m_results->setVisible(!m_hits.isEmpty());
    m_clear->setVisible(true);
}

void DocumentSearchPanel::clearResults()
{
    m_box->clear();
    m_results->clear();
    m_results->setVisible(false);
    m_summary->setVisible(false);
    m_clear->setVisible(false);
    emit cleared();
}
