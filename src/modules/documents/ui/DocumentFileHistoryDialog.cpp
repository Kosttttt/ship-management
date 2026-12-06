#include "modules/documents/ui/DocumentFileHistoryDialog.h"

#include "modules/documents/domain/DocumentAttachment.h"
#include "modules/documents/domain/DocumentRevisionLine.h"
#include "modules/documents/service/DocumentFilePublisher.h"
#include "modules/documents/ui/DocumentFileActions.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <optional>

namespace {

enum Column {
    VersionColumn,
    RevisionColumn,
    StatusColumn,
    DateColumn,
    SizeColumn,
    LabelColumn,
    NoteColumn,
    ColumnCount,
};

} // namespace

DocumentFileHistoryDialog::DocumentFileHistoryDialog(DocumentFilePublisher& publisher,
                                                     DocumentFileActions&   actions,
                                                     QWidget*               parent)
    : QDialog(parent)
    , m_publisher(publisher)
    , m_actions(actions)
{
    setObjectName(QStringLiteral("documentFileHistoryDialog"));
    setModal(true);
    DocumentWidgetState::rememberSize(this, QStringLiteral("fileHistory")); // §2.4

    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("fileVersionTable"));
    m_table->setColumnCount(ColumnCount);
    m_table->setHorizontalHeaderLabels({tr("Version"), tr("Revision"), tr("Status"),
                                        tr("Uploaded"), tr("Size"), tr("Label"),
                                        tr("What changed")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);

    m_openButton = new QPushButton(tr("&Open"), this);
    m_saveButton = new QPushButton(tr("Sa&ve as…"), this);
    m_openButton->setObjectName(QStringLiteral("openFileVersionButton"));
    m_saveButton->setObjectName(QStringLiteral("saveFileVersionAsButton"));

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
            &DocumentFileHistoryDialog::updateButtons);
    connect(m_table, &QTableWidget::doubleClicked, this,
            [this] { m_actions.open(selectedVersionId()); });
    connect(m_openButton, &QPushButton::clicked, this,
            [this] { m_actions.open(selectedVersionId()); });
    connect(m_saveButton, &QPushButton::clicked, this,
            [this] { m_actions.saveAs(selectedVersionId()); });
}

bool DocumentFileHistoryDialog::showFor(const QString& documentId,
                                        const QString& documentName,
                                        const QDate&   currentRevisionDate)
{
    setWindowTitle(tr("History — %1").arg(documentName));

    if (!m_publisher.versionsOf(documentId, &m_loaded)) {
        m_errorString = m_publisher.errorString();
        return false;
    }

    // document-control-register-spec.md §3.4: which revision is current, so
    // every older one can say it is superseded by it. The newest published
    // version is the current one — anything above it in the list has not been
    // published at all.
    std::optional<int> currentRevision;
    for (const DocumentFileVersion& version : m_loaded) {
        if (version.isPublished()) {
            currentRevision = *version.publishedAs;
            break;
        }
    }

    m_table->setRowCount(m_loaded.size());
    for (int row = 0; row < m_loaded.size(); ++row) {
        const DocumentFileVersion& version = m_loaded.at(row);

        auto* number = new QTableWidgetItem(tr("v%1").arg(version.sequence));
        number->setData(Qt::UserRole, version.id);
        m_table->setItem(row, VersionColumn, number);

        // Which revision this version is, or that nobody has published it —
        // the one thing this list is read for.
        m_table->setItem(row, RevisionColumn,
                         new QTableWidgetItem(version.isPublished()
                                                  ? tr("Rev %1").arg(*version.publishedAs)
                                                  : tr("not published")));
        // §3.3, §3.4: Current, superseded by which revision, or nothing to
        // say because it was never published.
        QString status;
        if (version.isPublished() && currentRevision.has_value()) {
            status = *version.publishedAs == *currentRevision
                         ? tr("Current")
                         : DocumentRevisionLine::supersededBy(*currentRevision,
                                                              currentRevisionDate);
        }
        m_table->setItem(row, StatusColumn, new QTableWidgetItem(status));

        m_table->setItem(row, DateColumn,
                         new QTableWidgetItem(version.uploadedAt.toLocalTime().toString(
                             QStringLiteral("dd MMM yyyy")))); // stored UTC, shown local
        m_table->setItem(row, SizeColumn,
                         new QTableWidgetItem(
                             DocumentAttachmentLimits::formatSize(version.sizeBytes)));
        m_table->setItem(row, LabelColumn, new QTableWidgetItem(version.label));
        m_table->setItem(row, NoteColumn, new QTableWidgetItem(version.note));
    }

    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->resizeColumnToContents(VersionColumn);
    m_table->resizeColumnToContents(RevisionColumn);
    if (!m_loaded.isEmpty()) {
        m_table->selectRow(0); // the newest, which is what the view showed
    }
    updateButtons();
    return true;
}

QString DocumentFileHistoryDialog::selectedVersionId() const
{
    const QList<QTableWidgetItem*> selected = m_table->selectedItems();
    if (selected.isEmpty()) {
        return QString();
    }
    QTableWidgetItem* first = m_table->item(selected.first()->row(), VersionColumn);
    return first == nullptr ? QString() : first->data(Qt::UserRole).toString();
}

void DocumentFileHistoryDialog::updateButtons()
{
    const bool onAVersion = !selectedVersionId().isEmpty();
    m_openButton->setEnabled(onAVersion);
    m_saveButton->setEnabled(onAVersion);
}
