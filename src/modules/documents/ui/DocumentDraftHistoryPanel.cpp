#include "modules/documents/ui/DocumentDraftHistoryPanel.h"

#include "core/HouseDate.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/service/DocumentDraftSnapshots.h"
#include "modules/documents/ui/DocumentRevisionDialog.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTextDocument>
#include <QVBoxLayout>

namespace {

// Date and time together: two copies of one afternoon are told apart by the
// time, and two from different weeks by the date. Stored UTC, shown local
// (CLAUDE.md §6.2).
QString takenText(const QDateTime& utc)
{
    const QDateTime local = utc.toLocalTime();
    return QStringLiteral("%1 %2").arg(HouseDate::text(local.date()),
                                       local.time().toString(QStringLiteral("HH:mm")));
}

} // namespace

DocumentDraftHistoryPanel::DocumentDraftHistoryPanel(DocumentDraftSnapshots& snapshots,
                                                     DocumentPageRepository& pages,
                                                     DocumentImageStore&     images,
                                                     QWidget*                parent)
    : QWidget(parent)
    , m_snapshots(snapshots)
    , m_pages(pages)
    , m_images(images)
{
    setObjectName(QStringLiteral("earlierDraftsPanel"));

    auto* heading = new QLabel(tr("Earlier drafts"), this);
    heading->setObjectName(QStringLiteral("earlierDraftsHeading"));
    QFont bold = heading->font();
    bold.setBold(true);
    heading->setFont(bold);

    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("earlierDraftsTable"));
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    // One at a time: every action here is about one copy, unlike the
    // revisions below, where Compare… wants two.
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);

    // Four rows of five, so the group never pushes the revisions off the
    // screen. The table scrolls if a fifth is there.
    m_table->setMaximumHeight(140);

    m_viewButton    = new QPushButton(tr("V&iew"), this);
    m_compareButton = new QPushButton(tr("Compare with c&urrent draft"), this);
    m_restoreButton = new QPushButton(tr("Resto&re…"), this);
    m_viewButton->setObjectName(QStringLiteral("viewDraftButton"));
    m_compareButton->setObjectName(QStringLiteral("compareDraftButton"));
    m_restoreButton->setObjectName(QStringLiteral("restoreDraftButton"));

    auto* buttonRow = new QHBoxLayout;
    buttonRow->setContentsMargins(0, 0, 0, 0);
    buttonRow->addWidget(m_viewButton);
    buttonRow->addWidget(m_compareButton);
    buttonRow->addWidget(m_restoreButton);
    buttonRow->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(heading);
    layout->addWidget(m_table);
    layout->addLayout(buttonRow);

    connect(m_table, &QTableWidget::itemSelectionChanged, this,
            &DocumentDraftHistoryPanel::updateButtons);
    connect(m_table, &QTableWidget::doubleClicked, this,
            &DocumentDraftHistoryPanel::viewSelected);
    connect(m_viewButton, &QPushButton::clicked, this,
            &DocumentDraftHistoryPanel::viewSelected);
    connect(m_compareButton, &QPushButton::clicked, this,
            &DocumentDraftHistoryPanel::compareSelected);
    connect(m_restoreButton, &QPushButton::clicked, this,
            &DocumentDraftHistoryPanel::restoreSelected);
}

bool DocumentDraftHistoryPanel::showFor(const DocumentPage& page, const QString& pageTitle,
                                        bool editable)
{
    m_page      = page;
    m_pageTitle = pageTitle;
    m_editable  = editable;
    m_restored  = false;

    return reload();
}

// Re-reads the list without touching which page this is or whether a
// restore has happened — which is why it is separate: a restore ends by
// reloading, and the first version of this reset the very flag it had just
// set, so the screen was never told to re-read the page.
bool DocumentDraftHistoryPanel::reload()
{
    if (!m_snapshots.listFor(m_page.id, &m_snapshotList)) {
        m_errorString = m_snapshots.errorString();
        setVisible(false);
        return false;
    }

    setVisible(!m_snapshotList.isEmpty());
    fillTable();
    updateButtons();
    return true;
}

void DocumentDraftHistoryPanel::fillTable()
{
    m_table->clear();
    m_table->setColumnCount(3);
    m_table->setHorizontalHeaderLabels({tr("Kept"), tr("Why"), tr("Begins")});
    m_table->setRowCount(int(m_snapshotList.size()));

    for (int row = 0; row < m_snapshotList.size(); ++row) {
        const DocumentDraftSnapshot& snapshot = m_snapshotList.at(row);
        m_table->setItem(row, 0, new QTableWidgetItem(takenText(snapshot.takenAt)));
        m_table->setItem(row, 1, new QTableWidgetItem(reasonText(snapshot.reason)));
        m_table->setItem(row, 2, new QTableWidgetItem(firstLineOf(snapshot.content)));
    }

    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->resizeColumnsToContents();
    if (!m_snapshotList.isEmpty()) {
        m_table->selectRow(0); // the most recent, which is the one usually wanted
    }
}

int DocumentDraftHistoryPanel::selectedRow() const
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    return rows.isEmpty() ? -1 : rows.first().row();
}

void DocumentDraftHistoryPanel::updateButtons()
{
    const bool one = selectedRow() >= 0;
    m_viewButton->setEnabled(one);
    m_compareButton->setEnabled(one);
    m_restoreButton->setEnabled(one && m_editable);
    m_restoreButton->setToolTip(
        m_editable ? QString()
                   : tr("This library is managed at the office and is read-only here."));
}

void DocumentDraftHistoryPanel::viewSelected()
{
    const int row = selectedRow();
    if (row < 0) {
        return;
    }
    const DocumentDraftSnapshot& snapshot = m_snapshotList.at(row);

    DocumentRevisionDialog* dialog = DocumentRevisionDialog::view(
        tr("%1 — %2, %3").arg(snapshot.title, reasonText(snapshot.reason).toLower(),
                               takenText(snapshot.takenAt)),
        snapshot.title, snapshot.content, m_images, this);
    dialog->exec();
    dialog->deleteLater();
}

// The copy on the left, what is in the editor now on the right — the way
// round every other comparison in this module reads, oldest first.
void DocumentDraftHistoryPanel::compareSelected()
{
    const int row = selectedRow();
    if (row < 0) {
        return;
    }
    const DocumentDraftSnapshot& snapshot = m_snapshotList.at(row);

    std::optional<DocumentPage> now;
    if (!m_pages.findById(m_page.id, &now) || !now.has_value()) {
        QMessageBox::warning(this, tr("Could not compare"), m_pages.errorString());
        return;
    }

    const QString legend = tr("Comparing the copy kept %1 (%2) with the draft as it is now")
                               .arg(takenText(snapshot.takenAt),
                                    reasonText(snapshot.reason).toLower());

    DocumentRevisionDialog* dialog =
        DocumentRevisionDialog::compare(legend, now->draftTitle.isEmpty() ? m_pageTitle
                                                                          : now->draftTitle,
                                        snapshot.content, now->draftContent, m_images, this);
    dialog->exec();
    dialog->deleteLater();
}

void DocumentDraftHistoryPanel::restoreSelected()
{
    const int row = selectedRow();
    if (row < 0 || !m_editable) {
        return;
    }
    const DocumentDraftSnapshot snapshot = m_snapshotList.at(row);

    QMessageBox confirm(this);
    confirm.setIcon(QMessageBox::Question);
    confirm.setWindowTitle(tr("Restore this earlier draft?"));
    confirm.setText(tr("Put the copy kept %1 back into the draft?").arg(
        takenText(snapshot.takenAt)));
    // §1: "so a restore can never lose anything either". Said plainly,
    // because the reader's fear here is losing the text they can see.
    confirm.setInformativeText(
        tr("The draft as it is now is kept here too, so you can change your mind."
           " Nothing is published."));
    confirm.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    confirm.setDefaultButton(QMessageBox::No);
    if (confirm.exec() != QMessageBox::Yes) {
        return;
    }

    // The current draft first, then the write — in that order, so a failure
    // between them leaves the copy rather than losing it.
    if (!m_snapshots.take(m_page.id, DraftSnapshotReason::BeforeRestoring)) {
        QMessageBox::warning(this, tr("Could not restore the draft"),
                             m_snapshots.errorString());
        return;
    }
    if (!m_pages.saveDraft(m_page.id, snapshot.title, snapshot.content)) {
        QMessageBox::warning(this, tr("Could not restore the draft"), m_pages.errorString());
        return;
    }

    m_restored = true;
    reload();
}

QString DocumentDraftHistoryPanel::reasonText(DraftSnapshotReason reason)
{
    switch (reason) {
    case DraftSnapshotReason::BeforeEditing:
        return tr("Before editing");
    case DraftSnapshotReason::BeforeDiscarding:
        return tr("Before discarding");
    case DraftSnapshotReason::BeforeRestoring:
        return tr("Before restoring");
    case DraftSnapshotReason::BeforeImport:
        return tr("Before import");
    }
    return tr("Before editing");
}

// Through QTextDocument rather than a regular expression over the markup:
// the content is the editor's own HTML, and the thing that reads it best is
// the thing that wrote it.
QString DocumentDraftHistoryPanel::firstLineOf(const QString& content)
{
    QTextDocument document;
    document.setHtml(content);

    const QStringList lines = document.toPlainText().split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            // Long enough to recognise, short enough not to stretch the
            // column across the dialog.
            return trimmed.size() > 80 ? trimmed.left(79) + QStringLiteral("…") : trimmed;
        }
    }
    return tr("(no text)");
}
