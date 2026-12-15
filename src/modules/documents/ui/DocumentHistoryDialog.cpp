#include "modules/documents/ui/DocumentHistoryDialog.h"

#include "modules/documents/domain/DocumentWords.h"

#include "modules/documents/domain/DocumentRevisionLine.h"

#include "modules/documents/data/DocumentAttachmentSets.h"
#include "modules/documents/service/DocumentRestorer.h"
#include "modules/documents/ui/DocumentDraftHistoryPanel.h"
#include "modules/documents/ui/DocumentRevisionDialog.h"
#include "modules/documents/ui/DocumentRevisionRows.h"

#include "modules/documents/ui/DocumentWidgetState.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

DocumentHistoryDialog::DocumentHistoryDialog(DocumentHistoryReader& history,
                                             DocumentRestorer&      restorer,
                                             DocumentImageStore&     images,
                                             DocumentAttachmentSets& sets,
                                             DocumentDraftSnapshots& snapshots,
                                             DocumentPageRepository& pages, QWidget* parent)
    : QDialog(parent)
    , m_history(history)
    , m_restorer(restorer)
    , m_images(images)
    , m_sets(sets)
    , m_comparisons(sets, images, this)
    , m_drafts(new DocumentDraftHistoryPanel(snapshots, pages, images, this))
{
    setObjectName(QStringLiteral("documentHistoryDialog"));
    setModal(true);
    // §2.4: about 70% of the window the first time, then whatever size it
    // was last left at. A history list that opens small and has to be
    // dragged bigger every time is a list nobody reads.
    DocumentWidgetState::rememberSize(this, QStringLiteral("history"));

    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("pageHistoryTable"));
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    // Two rows at once, so Compare… can mean "these two" without a second
    // dialog in the ordinary case (§2).
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);

    m_viewButton     = new QPushButton(tr("&View"), this);
    m_previousButton = new QPushButton(tr("Compare with &previous"), this);
    m_compareButton  = new QPushButton(tr("&Compare…"), this);
    m_restoreButton  = new QPushButton(tr("&Restore…"), this);
    m_viewButton->setObjectName(QStringLiteral("viewRevisionButton"));
    m_previousButton->setObjectName(QStringLiteral("compareWithPreviousButton"));
    m_compareButton->setObjectName(QStringLiteral("compareRevisionsButton"));
    m_restoreButton->setObjectName(QStringLiteral("restoreRevisionButton"));

    auto* buttonRow = new QHBoxLayout;
    buttonRow->setContentsMargins(0, 0, 0, 0);
    buttonRow->addWidget(m_viewButton);
    buttonRow->addWidget(m_previousButton);
    buttonRow->addWidget(m_compareButton);
    buttonRow->addWidget(m_restoreButton);
    buttonRow->addStretch();

    auto* closeBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(closeBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    // §1: above the published revisions. The group hides itself when the
    // page has no earlier drafts, which is most pages.
    layout->addWidget(m_drafts);
    layout->addWidget(m_table, 1);
    layout->addLayout(buttonRow);
    layout->addWidget(closeBox);

    connect(m_table, &QTableWidget::itemSelectionChanged, this,
            &DocumentHistoryDialog::updateButtons);
    connect(m_table, &QTableWidget::doubleClicked, this, &DocumentHistoryDialog::viewSelected);
    connect(m_viewButton, &QPushButton::clicked, this, &DocumentHistoryDialog::viewSelected);
    connect(m_previousButton, &QPushButton::clicked, this, [this] {
        m_comparisons.compareWithPrevious(m_entries, selectedRows());
    });
    connect(m_compareButton, &QPushButton::clicked, this, [this] {
        m_comparisons.compareWithAnother(
            m_entries, selectedRows(),
            [this](const DocumentHistoryReader::PageHistoryEntry& entry) {
                return DocumentRevisionRows::describe(entry, m_manualSpace);
            });
    });
    connect(m_restoreButton, &QPushButton::clicked, this,
            &DocumentHistoryDialog::restoreSelected);
}

bool DocumentHistoryDialog::showFor(const DocumentPage& page, const QString& pageTitle,
                                    bool manualSpace, bool editable)
{
    m_page        = page;
    m_pageTitle   = pageTitle;
    m_manualSpace = manualSpace;
    m_editable    = editable;

    setWindowTitle(tr("History — %1").arg(pageTitle));

    if (!m_history.listPageHistory(page.id, &m_entries)) {
        m_errorString = m_history.errorString();
        return false;
    }

    if (!m_drafts->showFor(page, pageTitle, editable)) {
        m_errorString = m_drafts->errorString();
        return false;
    }

    fillTable();
    updateButtons();
    return true;
}

void DocumentHistoryDialog::fillTable()
{
    DocumentRevisionRows::fill(m_table, m_entries, m_manualSpace);
}

bool DocumentHistoryDialog::didRestore() const
{
    return m_restored || m_drafts->didRestore();
}

QList<int> DocumentHistoryDialog::selectedRows() const
{
    QList<int> rows;
    for (const QModelIndex& index : m_table->selectionModel()->selectedRows()) {
        rows.append(index.row());
    }
    std::sort(rows.begin(), rows.end()); // newest first, as the table is ordered
    return rows;
}

void DocumentHistoryDialog::updateButtons()
{
    const QList<int> rows = selectedRows();

    m_viewButton->setEnabled(rows.size() == 1);
    m_compareButton->setEnabled(rows.size() == 1 || rows.size() == 2);

    // Nothing before the page's first revision, so there is nothing to
    // compare it with.
    const bool hasPrevious = rows.size() == 1 && rows.first() + 1 < m_entries.size();
    m_previousButton->setEnabled(hasPrevious);

    m_restoreButton->setEnabled(m_editable && rows.size() == 1);
    m_restoreButton->setToolTip(
        m_editable ? QString()
                   : tr("This space is managed at the office and is read-only here."));
}

void DocumentHistoryDialog::viewSelected()
{
    const QList<int> rows = selectedRows();
    if (rows.size() != 1) {
        return;
    }

    const DocumentHistoryReader::PageHistoryEntry& entry = m_entries.at(rows.first());

    // §3.4: the red bar on anything but the revision in force, which is
    // row 0.
    QString banner;
    if (rows.first() > 0 && !m_entries.isEmpty()) {
        const DocumentHistoryReader::PageHistoryEntry& current = m_entries.first();
        banner = DocumentRevisionLine::supersededBanner(
            m_manualSpace && current.manualNumber.has_value() ? *current.manualNumber
                                                              : current.revision.number);
    }

    DocumentRevisionDialog* dialog = DocumentRevisionDialog::view(
        tr("%1 — %2").arg(entry.revision.title, DocumentRevisionRows::describe(entry, m_manualSpace)),
        entry.revision.title,
        entry.revision.content, m_images, this, banner);
    dialog->exec();
    dialog->deleteLater();
}

void DocumentHistoryDialog::restoreSelected()
{
    const QList<int> rows = selectedRows();
    if (rows.size() != 1 || !m_editable) {
        return;
    }

    const DocumentHistoryReader::PageHistoryEntry& entry = m_entries.at(rows.first());

    // §5: the draft is replaced, so ask when there is one to lose.
    if (m_page.hasDraft()) {
        QMessageBox confirm(this);
        confirm.setIcon(QMessageBox::Question);
        confirm.setWindowTitle(tr("Replace the draft?"));
        confirm.setText(tr("This replaces your unpublished changes to %1.").arg(m_pageTitle));
        confirm.setInformativeText(
            tr("%1 becomes the %2's draft. Nothing is published until you publish it.")
                .arg(DocumentRevisionRows::describe(entry, m_manualSpace),
                     DocumentWords::child(m_manualSpace ? SpaceKind::Manual
                                                        : SpaceKind::Collection)));
        confirm.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        confirm.setDefaultButton(QMessageBox::No);
        if (confirm.exec() != QMessageBox::Yes) {
            return;
        }
    }

    if (!m_restorer.restoreIntoDraft(entry.revision.id)) {
        QMessageBox::warning(this, tr("Could not restore the revision"),
                             m_restorer.errorString());
        return;
    }

    m_restored = true;
    // Closed rather than left open: the page now has an unpublished change,
    // and that is where the author's attention belongs.
    accept();
}
