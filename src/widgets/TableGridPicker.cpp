#include "widgets/TableGridPicker.h"

#include <QMouseEvent>
#include <QPainter>

namespace {

constexpr int kCell   = 18; // one cell's side, in pixels
constexpr int kMargin = 6;
constexpr int kLabel  = 18; // room under the grid for "3 × 4"

} // namespace

TableGridPicker::TableGridPicker(int maxRows, int maxColumns, QWidget* parent)
    : QWidget(parent)
    , m_maxRows(qMax(1, maxRows))
    , m_maxColumns(qMax(1, maxColumns))
{
    setObjectName(QStringLiteral("tableGridPicker"));
    setMouseTracking(true); // the highlight follows the pointer without a press
    setCursor(Qt::PointingHandCursor);
}

QSize TableGridPicker::sizeHint() const
{
    return QSize(kMargin * 2 + m_maxColumns * kCell,
                 kMargin * 2 + m_maxRows * kCell + kLabel);
}

void TableGridPicker::highlight(int rows, int columns)
{
    m_rows    = qBound(0, rows, m_maxRows);
    m_columns = qBound(0, columns, m_maxColumns);
    update();
}

QSize TableGridPicker::cellAt(const QPoint& point) const
{
    const int column = (point.x() - kMargin) / kCell + 1;
    const int row    = (point.y() - kMargin) / kCell + 1;
    if (point.x() < kMargin || point.y() < kMargin || row < 1 || column < 1 || row > m_maxRows
        || column > m_maxColumns) {
        return QSize(0, 0);
    }
    return QSize(column, row);
}

void TableGridPicker::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);

    const QColor line      = palette().color(QPalette::Mid);
    const QColor chosenFill = palette().color(QPalette::Highlight);

    for (int row = 0; row < m_maxRows; ++row) {
        for (int column = 0; column < m_maxColumns; ++column) {
            const QRect cell(kMargin + column * kCell, kMargin + row * kCell, kCell, kCell);
            const bool  inside = row < m_rows && column < m_columns;
            painter.fillRect(cell.adjusted(1, 1, -1, -1),
                             inside ? chosenFill : palette().color(QPalette::Base));
            painter.setPen(line);
            painter.drawRect(cell.adjusted(1, 1, -1, -1));
        }
    }

    // "3 × 4" under the grid, so the size is in words as well as in squares.
    painter.setPen(palette().color(QPalette::WindowText));
    const QRect labelArea(kMargin, kMargin + m_maxRows * kCell,
                          m_maxColumns * kCell, kLabel);
    painter.drawText(labelArea, Qt::AlignCenter,
                     m_rows > 0 ? tr("%1 × %2").arg(m_rows).arg(m_columns)
                                : tr("Pick a size"));
}

void TableGridPicker::mouseMoveEvent(QMouseEvent* event)
{
    const QSize at = cellAt(event->position().toPoint());
    if (at.width() != m_columns || at.height() != m_rows) {
        m_columns = at.width();
        m_rows    = at.height();
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void TableGridPicker::mousePressEvent(QMouseEvent* event)
{
    const QSize at = cellAt(event->position().toPoint());
    if (at.width() > 0 && at.height() > 0) {
        emit chosen(at.height(), at.width());
    }
    QWidget::mousePressEvent(event);
}

void TableGridPicker::leaveEvent(QEvent* event)
{
    m_rows    = 0;
    m_columns = 0;
    update();
    QWidget::leaveEvent(event);
}
