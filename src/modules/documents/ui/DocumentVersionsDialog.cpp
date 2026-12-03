#include "modules/documents/ui/DocumentVersionsDialog.h"

#include "modules/documents/data/DocumentAttachmentVersions.h"
#include "modules/documents/ui/DocumentAttachmentActions.h"

#include "modules/documents/ui/DocumentWidgetState.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

enum Column {
    VersionColumn,
    DateColumn,
    ByColumn,
    SizeColumn,
    NoteColumn,
    ColumnCount,
};

} // namespace

DocumentVersionsDialog::DocumentVersionsDialog(DocumentAttachmentVersions& versions,
                                               DocumentAttachmentActions&  actions,
                                               QWidget*                    parent)
    : QDialog(parent)
    , m_versions(versions)
    , m_actions(actions)
{
    setObjectName(QStringLiteral("documentVersionsDialog"));
    setModal(true);
    DocumentWidgetState::rememberSize(this, QStringLiteral("versions")); // §2.4

    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("attachmentVersionTable"));
    m_table->setColumnCount(ColumnCount);
    m_table->setHorizontalHeaderLabels(
        {tr("Version"), tr("Date"), tr("By"), tr("Size"), tr("What changed")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);

    m_openButton = new QPushButton(tr("&Open"), this);
    m_saveButton = new QPushButton(tr("Sa&ve as…"), this);
    m_openButton->setObjectName(QStringLiteral("openVersionButton"));
    m_saveButton->setObjectName(QStringLiteral("saveVersionAsButton"));

    auto* buttons = new QHBoxLayout;
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->addWidget(m_openButton);
    buttons->addWidget(m_saveButton);
    buttons->addStretch();

    auto* closeBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(closeBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_table, 1);
    layout->addLayout(buttons);
    layout->addWidget(closeBox);

    connect(m_table, &QTableWidget::itemSelectionChanged, this,
            &DocumentVersionsDialog::updateButtons);
    connect(m_table, &QTableWidget::doubleClicked, this,
            [this] { m_actions.openVersion(selectedVersionId()); });
    connect(m_openButton, &QPushButton::clicked, this,
            [this] { m_actions.openVersion(selectedVersionId()); });
    connect(m_saveButton, &QPushButton::clicked, this,
            [this] { m_actions.saveVersionAs(selectedVersionId()); });
}

bool DocumentVersionsDialog::showFor(const DocumentAttachment& attachment)
{
    setWindowTitle(tr("Versions — %1").arg(attachment.name));

    if (!m_versions.list(attachment.id, &m_loaded)) {
        m_errorString = m_versions.errorString();
        return false;
    }

    m_table->setRowCount(m_loaded.size());
    for (int row = 0; row < m_loaded.size(); ++row) {
        const DocumentAttachmentVersion& version = m_loaded.at(row);

        auto* number = new QTableWidgetItem(tr("v%1").arg(version.sequence));
        number->setData(Qt::UserRole, version.id);
        // Which one the page is published with, so an old revision's file is
        // not mistaken for the current one (§1.2).
        if (attachment.published.isValid() && version.id == attachment.published.id) {
            number->setText(tr("v%1 (published)").arg(version.sequence));
        }

        m_table->setItem(row, VersionColumn, number);
        m_table->setItem(row, DateColumn,
                         new QTableWidgetItem(version.createdAtUtc.toLocalTime().toString(
                             QStringLiteral("dd MMM yyyy")))); // stored UTC, shown local
        m_table->setItem(row, ByColumn, new QTableWidgetItem(version.createdBy));
        m_table->setItem(row, SizeColumn,
                         new QTableWidgetItem(
                             DocumentAttachmentLimits::formatSize(version.sizeBytes)));
        m_table->setItem(row, NoteColumn, new QTableWidgetItem(version.note));
    }

    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->resizeColumnToContents(VersionColumn);
    if (!m_loaded.isEmpty()) {
        m_table->selectRow(0); // the newest, which is what the list showed
    }
    updateButtons();
    return true;
}

QString DocumentVersionsDialog::selectedVersionId() const
{
    const QList<QTableWidgetItem*> selected = m_table->selectedItems();
    if (selected.isEmpty()) {
        return QString();
    }
    QTableWidgetItem* first = m_table->item(selected.first()->row(), VersionColumn);
    return first == nullptr ? QString() : first->data(Qt::UserRole).toString();
}

void DocumentVersionsDialog::updateButtons()
{
    const bool onAVersion = !selectedVersionId().isEmpty();
    m_openButton->setEnabled(onAVersion);
    m_saveButton->setEnabled(onAVersion);
}
