#include "modules/documents/ui/DocumentAttachmentPanel.h"

#include "modules/documents/data/DocumentAttachmentRepository.h"
#include "modules/documents/ui/DocumentAttachmentRow.h"
#include "modules/documents/ui/DocumentWidgetState.h"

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
    m_table->setColumnCount(DocumentAttachmentRow::columnCount());
    m_table->setHorizontalHeaderLabels(DocumentAttachmentRow::headings());
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    // Enough for three or four files without taking the page's room; the
    // splitter above it is where somebody who wants more drags.
    m_table->setMaximumHeight(160);

    // §2.3: Add file stays a button; everything that acts on the selected
    // file moves behind a [...] menu, and onto the right-click menu of a row.
    // §1: named for what it does and marked with a +, because "Add file…"
    // beside a list of files read as a heading rather than a button.
    m_addButton = new QPushButton(tr("+ &Attach file"), this);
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
    // clicked, not toggled: setFolded() sets the check state itself whenever
    // the list is re-read, and toggled would make that look like a choice the
    // reader had made and write it down.
    //
    // document-library-spec.md §5: the fold state is remembered. Written only
    // when the reader decides it, never when the list redraws.
    connect(m_heading, &QToolButton::clicked, this,
            [this](bool folded) { setFoldedByUser(folded); });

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
    m_pageId            = pageId;
    m_editable          = editable;
    m_unavailableReason.clear();
    reload();
}

void DocumentAttachmentPanel::showUnavailable(const QString& reason)
{
    // §6: the column becomes a strip that says why, instead of disappearing.
    // A reader who folded it on a File document used to be left with nothing
    // on screen to fold back (§1).
    m_pageId.clear();
    m_editable          = false;
    m_unavailableReason = reason;
    m_loaded.clear();
    fillTable();
    setFolded(true);
    updateButtons();
}

void DocumentAttachmentPanel::setFoldedByUser(bool folded)
{
    // The toggle above the page and the strip's own button both come here,
    // so a fold made from either is written down the same way (§6).
    if (m_unavailableReason.isEmpty()) {
        DocumentWidgetState::setFoldedState(foldKey(), folded);
    }
    setFolded(folded);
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
    // document-library-spec.md §5 adds "and remembered": a fold the reader
    // chose now lasts across pages and across runs, and the rule above is
    // what applies until they have ever chosen one.
    //
    // documents-editor-redesign-spec.md §1 changed the rule it applies
    // until then: open, even with no files in it. Folded-when-empty hid the
    // only way to attach one, which is how the developer came to report
    // that they could not find attaching at all.
    //
    // Not read back from the widget: QWidget::isVisible() is false for every
    // child of a window that has not been shown yet, so asking it would have
    // left the section folded on a page that has files.
    setFolded(DocumentWidgetState::foldedState(foldKey(), false));
    updateButtons();
}

void DocumentAttachmentPanel::fillTable()
{
    // The selected file is kept selected across a reload, so adding a
    // version does not move the reader off the row they were on.
    DocumentAttachmentRow::fill(m_table, m_loaded, selectedAttachmentId());
}

QString DocumentAttachmentPanel::selectedAttachmentId() const
{
    const QList<QTableWidgetItem*> selected = m_table->selectedItems();
    if (selected.isEmpty()) {
        return QString();
    }
    return DocumentAttachmentRow::idOfRow(m_table, selected.first()->row());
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

QString DocumentAttachmentPanel::foldKey()
{
    return QStringLiteral("attachments");
}

void DocumentAttachmentPanel::setFolded(bool folded)
{
    m_folded = folded;
    m_body->setVisible(!folded);
    m_heading->setChecked(folded);

    if (m_unavailableReason.isEmpty()) {
        // §2.3 and §6: "◂ Attachments (2)" when folded, "▾ Attachments (2)"
        // when open — the count is on the heading either way, so files are
        // never invisible even when the list is.
        m_heading->setText(tr("%1 Attachments (%2)")
                               .arg(folded ? QStringLiteral("◂") : QStringLiteral("▾"))
                               .arg(m_loaded.size()));
        m_heading->setEnabled(true);
        m_heading->setToolTip(folded ? tr("Show the attachments") : tr("Hide the attachments"));
    } else {
        // §6: a File document or a folder. The strip stays on screen and
        // says why there is nothing in it, rather than the column vanishing.
        m_heading->setText(tr("◂ Attachments"));
        m_heading->setEnabled(false);
        m_heading->setToolTip(m_unavailableReason);
    }

    // document-library-spec.md §5: this is a column of its own now, so a
    // folded list is a narrow column rather than a wide empty one, and the
    // splitter hands the room to the page.
    setMaximumWidth(folded ? m_heading->sizeHint().width() + 8 : QWIDGETSIZE_MAX);

    emit foldChanged(folded);
}
