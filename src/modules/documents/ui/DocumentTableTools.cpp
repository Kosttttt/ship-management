#include "modules/documents/ui/DocumentTableTools.h"

#include "modules/documents/ui/DocumentBoxes.h"

#include "modules/documents/ui/DocumentRichEdit.h"

#include <QAction>
#include <QHBoxLayout>
#include <QMenu>
#include <QTextCursor>
#include <QTextTable>
#include <QToolButton>

DocumentTableTools::DocumentTableTools(DocumentRichEdit* editor, QWidget* parent)
    : QObject(parent)
    , m_editor(editor)
{
    m_rowAbove = new QAction(tr("Insert row above"), this);
    m_rowAbove->setObjectName(QStringLiteral("tableRowAboveAction"));
    m_rowBelow = new QAction(tr("Insert row below"), this);
    m_rowBelow->setObjectName(QStringLiteral("tableRowBelowAction"));
    m_columnLeft = new QAction(tr("Insert column left"), this);
    m_columnLeft->setObjectName(QStringLiteral("tableColumnLeftAction"));
    m_columnRight = new QAction(tr("Insert column right"), this);
    m_columnRight->setObjectName(QStringLiteral("tableColumnRightAction"));
    m_deleteRow = new QAction(tr("Delete row"), this);
    m_deleteRow->setObjectName(QStringLiteral("tableDeleteRowAction"));
    m_deleteColumn = new QAction(tr("Delete column"), this);
    m_deleteColumn->setObjectName(QStringLiteral("tableDeleteColumnAction"));
    m_deleteTable = new QAction(tr("Delete table"), this);
    m_deleteTable->setObjectName(QStringLiteral("tableDeleteTableAction"));

    // Checkable: it shows whether the table has a header row as well as
    // setting it, which is what "header row on/off" means.
    m_headerRow = new QAction(tr("Header row"), this);
    m_headerRow->setObjectName(QStringLiteral("tableHeaderRowAction"));
    m_headerRow->setCheckable(true);

    connect(m_rowAbove, &QAction::triggered, this, [this] { insertRow(/*above=*/true); });
    connect(m_rowBelow, &QAction::triggered, this, [this] { insertRow(/*above=*/false); });
    connect(m_columnLeft, &QAction::triggered, this, [this] { insertColumn(/*left=*/true); });
    connect(m_columnRight, &QAction::triggered, this, [this] { insertColumn(/*left=*/false); });
    connect(m_deleteRow, &QAction::triggered, this, &DocumentTableTools::deleteRow);
    connect(m_deleteColumn, &QAction::triggered, this, &DocumentTableTools::deleteColumn);
    connect(m_deleteTable, &QAction::triggered, this, &DocumentTableTools::deleteTable);
    connect(m_headerRow, &QAction::triggered, this, &DocumentTableTools::toggleHeaderRow);

    // The bar. A row of small flat buttons rather than a QToolBar, so it
    // reads as a strip belonging to the toolbar above it.
    m_bar = new QWidget(parent);
    m_bar->setObjectName(QStringLiteral("documentTableBar"));
    auto* row = new QHBoxLayout(m_bar);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(2);
    for (QAction* action : {m_rowAbove, m_rowBelow, m_columnLeft, m_columnRight, m_deleteRow,
                            m_deleteColumn, m_deleteTable, m_headerRow}) {
        auto* button = new QToolButton(m_bar);
        button->setObjectName(action->objectName() + QStringLiteral("Button"));
        button->setDefaultAction(action);
        button->setAutoRaise(true);
        row->addWidget(button);
    }
    row->addStretch(1);
    m_bar->hide();

    connect(m_editor, &QTextEdit::cursorPositionChanged, this,
            &DocumentTableTools::followCursor);
    followCursor();
}

void DocumentTableTools::addItemsTo(QMenu* menu)
{
    if (menu == nullptr || !inTable()) {
        return;
    }

    // Filled now rather than once, because the header-row tick has to show
    // the state of this table.
    followCursor();

    menu->addSeparator();
    menu->addAction(m_rowAbove);
    menu->addAction(m_rowBelow);
    menu->addAction(m_columnLeft);
    menu->addAction(m_columnRight);
    menu->addSeparator();
    menu->addAction(m_deleteRow);
    menu->addAction(m_deleteColumn);
    menu->addAction(m_deleteTable);
    menu->addSeparator();
    menu->addAction(m_headerRow);
}

namespace {

// **The table the cursor is in, unless it is a box**
// (documents-editor-fixes-spec.md §2.3).
//
// A Warning, Caution or Note box is stored as a one-cell table, which is
// what makes it survive save, publish, Compare and Word paste. The cost of
// that choice is this: to QTextCursor a box *is* a table, so the contextual
// table bar appeared inside one and offered to add rows to it, give it a
// header row and delete it. "Insert row below" in a Warning produced a box
// with an empty, unlabelled second half — which is not a box any more, and
// which the reader of a procedure would see as a drawing mistake.
//
// So every table operation asks for the table through here. One place, so a
// new operation added later cannot forget.
QTextTable* editableTableAt(const QTextCursor& cursor)
{
    QTextTable* table = cursor.currentTable();
    if (table == nullptr || DocumentBoxes::boxAt(cursor) != nullptr) {
        return nullptr;
    }
    return table;
}

} // namespace

bool DocumentTableTools::inTable() const
{
    return m_editor != nullptr && editableTableAt(m_editor->textCursor()) != nullptr;
}

// §3: "when the cursor is in a table a small bar appears under the toolbar".
// It is the appearing that matters: the old four buttons were always there
// and usually did nothing.
void DocumentTableTools::setSuppressed(bool suppressed)
{
    m_suppressed = suppressed;
    followCursor();
}

void DocumentTableTools::followCursor()
{
    const bool  inside = inTable() && !m_suppressed;
    QTextTable* table  = inside ? editableTableAt(m_editor->textCursor()) : nullptr;

    m_bar->setVisible(inside);
    for (QAction* action : {m_rowAbove, m_rowBelow, m_columnLeft, m_columnRight, m_deleteRow,
                            m_deleteColumn, m_deleteTable, m_headerRow}) {
        action->setEnabled(inside);
    }

    if (table != nullptr) {
        m_headerRow->setChecked(table->format().headerRowCount() > 0);

        // The last row or column cannot be deleted: a table with no rows is
        // not a table, and Delete table is the item for that.
        m_deleteRow->setEnabled(table->rows() > 1);
        m_deleteColumn->setEnabled(table->columns() > 1);
    }
}

void DocumentTableTools::insertRow(bool above)
{
    QTextCursor cursor = m_editor->textCursor();
    QTextTable* table  = editableTableAt(cursor);
    if (table == nullptr) {
        return;
    }
    const int row = table->cellAt(cursor).row();
    table->insertRows(above ? row : row + 1, 1);
}

void DocumentTableTools::insertColumn(bool left)
{
    QTextCursor cursor = m_editor->textCursor();
    QTextTable* table  = editableTableAt(cursor);
    if (table == nullptr) {
        return;
    }
    const int column = table->cellAt(cursor).column();
    table->insertColumns(left ? column : column + 1, 1);
}

void DocumentTableTools::deleteRow()
{
    QTextCursor cursor = m_editor->textCursor();
    QTextTable* table  = editableTableAt(cursor);
    if (table == nullptr || table->rows() <= 1) {
        return;
    }
    table->removeRows(table->cellAt(cursor).row(), 1);
}

void DocumentTableTools::deleteColumn()
{
    QTextCursor cursor = m_editor->textCursor();
    QTextTable* table  = editableTableAt(cursor);
    if (table == nullptr || table->columns() <= 1) {
        return;
    }
    table->removeColumns(table->cellAt(cursor).column(), 1);
}

void DocumentTableTools::deleteTable()
{
    QTextCursor cursor = m_editor->textCursor();
    QTextTable* table  = editableTableAt(cursor);
    if (table == nullptr) {
        return;
    }

    // Everything the table occupied, the table itself included. Taken by
    // position rather than by QTextTable's own removal, because removing
    // every row leaves an empty frame behind.
    QTextCursor whole(m_editor->document());
    whole.setPosition(table->firstPosition() - 1);
    whole.setPosition(table->lastPosition() + 1, QTextCursor::KeepAnchor);
    whole.removeSelectedText();
}

void DocumentTableTools::toggleHeaderRow()
{
    QTextCursor cursor = m_editor->textCursor();
    QTextTable* table  = editableTableAt(cursor);
    if (table == nullptr) {
        return;
    }
    QTextTableFormat format = table->format();
    format.setHeaderRowCount(format.headerRowCount() > 0 ? 0 : 1);
    table->setFormat(format);
    m_headerRow->setChecked(format.headerRowCount() > 0);
}
