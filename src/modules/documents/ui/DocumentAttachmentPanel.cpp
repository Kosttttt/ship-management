#include "modules/documents/ui/DocumentAttachmentPanel.h"

#include "modules/documents/data/DocumentAttachmentRepository.h"

#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QAction>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QToolButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

enum Column {
    NameColumn,
    VersionColumn,
    SizeColumn,
    DateColumn,
    ChangeColumn,
    DescriptionColumn,
    ColumnCount,
};

QString changeLabel(const DocumentAttachment& attachment)
{
    switch (attachment.change()) {
    case DocumentAttachment::Change::Added:
        return DocumentAttachmentPanel::tr("new");
    case DocumentAttachment::Change::NewVersion:
        return DocumentAttachmentPanel::tr("new version");
    case DocumentAttachment::Change::Removed:
        return DocumentAttachmentPanel::tr("to be removed");
    case DocumentAttachment::Change::None:
        break;
    }
    return QString();
}

} // namespace

DocumentAttachmentPanel::DocumentAttachmentPanel(DocumentAttachmentRepository& attachments,
                                                 QWidget*                      parent)
    : QWidget(parent)
    , m_attachments(attachments)
{
    // documents-layout-spec.md §2.3: a foldable section, folded when the
    // page has no files — so a page without attachments costs nothing but a
    // line, and the page above it gets the height.
    m_heading = new QToolButton(this);
    m_heading->setObjectName(QStringLiteral("attachmentsFoldButton"));
    m_heading->setAutoRaise(true);
    m_heading->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_heading->setCheckable(true);
    QFont headingFont = m_heading->font();
    headingFont.setBold(true);
    m_heading->setFont(headingFont);

    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("attachmentTable"));
    m_table->setColumnCount(ColumnCount);
    m_table->setHorizontalHeaderLabels({tr("Name"), tr("Version"), tr("Size"), tr("Date"),
                                        tr("Change"), tr("Description")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    // Enough for three or four files without taking the page's room; the
    // splitter above it is where somebody who wants more drags.
    m_table->setMaximumHeight(160);

    // §2.3: Add file stays a button; everything that acts on the selected
    // file moves behind a [...] menu, and onto the right-click menu of a row.
    m_addButton = new QPushButton(tr("&Add file…"), this);
    m_addButton->setObjectName(QStringLiteral("addAttachmentButton"));

    m_menuButton = new QToolButton(this);
    m_menuButton->setObjectName(QStringLiteral("attachmentMenuButton"));
    m_menuButton->setText(QStringLiteral("⋯"));
    m_menuButton->setToolTip(tr("The selected file"));
    m_menuButton->setPopupMode(QToolButton::InstantPopup);

    m_fileMenu       = new QMenu(this);
    m_uploadButton   = m_fileMenu->addAction(tr("Upload new version…"));
    m_openButton     = m_fileMenu->addAction(tr("Open"));
    m_saveAsButton   = m_fileMenu->addAction(tr("Save as…"));
    m_versionsButton = m_fileMenu->addAction(tr("Versions…"));
    m_fileMenu->addSeparator();
    m_removeButton = m_fileMenu->addAction(tr("Remove"));

    m_uploadButton->setObjectName(QStringLiteral("uploadAttachmentVersionButton"));
    m_openButton->setObjectName(QStringLiteral("openAttachmentButton"));
    m_saveAsButton->setObjectName(QStringLiteral("saveAttachmentAsButton"));
    m_removeButton->setObjectName(QStringLiteral("removeAttachmentButton"));
    m_versionsButton->setObjectName(QStringLiteral("attachmentVersionsButton"));
    m_menuButton->setMenu(m_fileMenu);

    auto* buttons = new QHBoxLayout;
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->addWidget(m_addButton);
    buttons->addWidget(m_menuButton);
    buttons->addStretch();

    // The table and the buttons fold away together, which is what the
    // heading toggles.
    m_body             = new QWidget(this);
    auto* bodyLayout   = new QVBoxLayout(m_body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->addWidget(m_table);
    bodyLayout->addLayout(buttons);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_heading);
    layout->addWidget(m_body);

    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_table, &QTableWidget::customContextMenuRequested, this,
            [this](const QPoint& where) {
                // Right-clicking a row selects it first, so the menu acts on
                // what was clicked.
                if (QTableWidgetItem* item = m_table->itemAt(where)) {
                    m_table->selectRow(item->row());
                }
                updateButtons();
                m_fileMenu->exec(m_table->viewport()->mapToGlobal(where));
            });
    connect(m_heading, &QToolButton::toggled, this, &DocumentAttachmentPanel::setFolded);

    connect(m_table, &QTableWidget::itemSelectionChanged, this,
            &DocumentAttachmentPanel::updateButtons);
    connect(m_addButton, &QPushButton::clicked, this, &DocumentAttachmentPanel::addRequested);

    // Each of these acts on the selected file, so the id is read here and
    // the action never has to ask the table about it.
    connect(m_uploadButton, &QAction::triggered, this,
            [this] { emit uploadRequested(selectedAttachmentId()); });
    connect(m_openButton, &QAction::triggered, this,
            [this] { emit openRequested(selectedAttachmentId()); });
    connect(m_saveAsButton, &QAction::triggered, this,
            [this] { emit saveAsRequested(selectedAttachmentId()); });
    connect(m_removeButton, &QAction::triggered, this,
            [this] { emit removeRequested(selectedAttachmentId()); });
    connect(m_versionsButton, &QAction::triggered, this,
            [this] { emit versionsRequested(selectedAttachmentId()); });
    connect(m_table, &QTableWidget::doubleClicked, this,
            [this] { emit openRequested(selectedAttachmentId()); });
}

void DocumentAttachmentPanel::showFor(const QString& pageId, bool editable)
{
    m_pageId   = pageId;
    m_editable = editable;
    reload();
}

void DocumentAttachmentPanel::reload()
{
    m_loaded.clear();
    if (!m_pageId.isEmpty() && !m_attachments.listForPage(m_pageId, &m_loaded)) {
        QMessageBox::warning(this, tr("Could not read the attachments"),
                             m_attachments.errorString());
    }
    fillTable();
    // Folded when there is nothing in it (§2.3), and otherwise left as the
    // reader had it — folding is theirs to decide once there is something
    // to look at.
    //
    // Folded when empty and open when there is something, every time the
    // page is re-read. A fold the reader chose lasts until they move to
    // another page, which is where the count they folded away stops being
    // the count in front of them.
    //
    // Not read back from the widget: QWidget::isVisible() is false for every
    // child of a window that has not been shown yet, so asking it would have
    // left the section folded on a page that has files.
    setFolded(m_loaded.isEmpty());
    updateButtons();
}

void DocumentAttachmentPanel::fillTable()
{
    const QString selected = selectedAttachmentId();

    m_table->setRowCount(m_loaded.size());
    for (int row = 0; row < m_loaded.size(); ++row) {
        const DocumentAttachment& attachment = m_loaded.at(row);

        auto* name = new QTableWidgetItem(attachment.name);
        name->setData(Qt::UserRole, attachment.id);

        auto* version = new QTableWidgetItem(
            attachment.latest.sequence > 0 ? tr("v%1").arg(attachment.latest.sequence)
                                           : QString());
        auto* size = new QTableWidgetItem(
            DocumentAttachmentLimits::formatSize(attachment.latest.sizeBytes));
        auto* date = new QTableWidgetItem(
            attachment.latest.createdAtUtc.toLocalTime().toString(
                QStringLiteral("dd MMM yyyy"))); // stored UTC, shown local
        auto* change      = new QTableWidgetItem(changeLabel(attachment));
        auto* description = new QTableWidgetItem(attachment.description);

        if (attachment.change() == DocumentAttachment::Change::Removed) {
            // Struck through while it is on its way out, the same marking a
            // page withdrawn from a manual gets (§1.2).
            QFont marked = name->font();
            marked.setStrikeOut(true);
            name->setFont(marked);
            description->setFont(marked);
        }

        m_table->setItem(row, NameColumn, name);
        m_table->setItem(row, VersionColumn, version);
        m_table->setItem(row, SizeColumn, size);
        m_table->setItem(row, DateColumn, date);
        m_table->setItem(row, ChangeColumn, change);
        m_table->setItem(row, DescriptionColumn, description);

        if (attachment.id == selected) {
            m_table->selectRow(row);
        }
    }

    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->resizeColumnToContents(NameColumn);
}

QString DocumentAttachmentPanel::selectedAttachmentId() const
{
    const QList<QTableWidgetItem*> selected = m_table->selectedItems();
    if (selected.isEmpty()) {
        return QString();
    }
    QTableWidgetItem* name = m_table->item(selected.first()->row(), NameColumn);
    return name == nullptr ? QString() : name->data(Qt::UserRole).toString();
}

void DocumentAttachmentPanel::updateButtons()
{
    const bool onAPage   = !m_pageId.isEmpty();
    const bool onAFile   = !selectedAttachmentId().isEmpty();

    // Reading is allowed wherever the page is; changing is not (§1.5).
    m_addButton->setEnabled(onAPage && m_editable);
    m_uploadButton->setEnabled(onAFile && m_editable);
    m_removeButton->setEnabled(onAFile && m_editable);
    m_openButton->setEnabled(onAFile);
    m_saveAsButton->setEnabled(onAFile);
    m_versionsButton->setEnabled(onAFile);

    const QString readOnly =
        m_editable ? QString()
                   : tr("This space is managed at the office and is read-only here.");
    m_addButton->setToolTip(readOnly);
    m_uploadButton->setToolTip(readOnly);
    m_removeButton->setToolTip(readOnly);

    // A file marked to go is undone with Remove again, so the button says so
    // rather than offering to remove it twice (§1.2).
    for (const DocumentAttachment& attachment : m_loaded) {
        if (attachment.id == selectedAttachmentId()) {
            m_removeButton->setText(attachment.removePending ? tr("Undo &remove")
                                                             : tr("&Remove"));
            break;
        }
    }
}

void DocumentAttachmentPanel::setFolded(bool folded)
{
    m_folded = folded;
    // §2.3: "▸ Attachments (2)" when folded, "▾" when open — and the count
    // is on the heading either way, so a folded section still says whether
    // there is anything in it.
    m_body->setVisible(!folded);
    m_heading->setChecked(folded);
    m_heading->setText(tr("%1 Attachments (%2)")
                           .arg(folded ? QStringLiteral("▸") : QStringLiteral("▾"))
                           .arg(m_loaded.size()));
}
