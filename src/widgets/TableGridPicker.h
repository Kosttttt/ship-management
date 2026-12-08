#pragma once

#include <QSize>
#include <QWidget>

// **Pick a table size by dragging over a grid**
// (documents-editor-redesign-spec.md §3: "Table (grid picker up to 8×8)").
//
//     ┌─┬─┬─┬─┐
//     ├─┼─┼─┼─┤   3 × 4
//     ├─┼─┼─┼─┤
//     └─┴─┴─┴─┘
//
// What it replaces: two QInputDialogs in a row, one asking for rows and one
// for columns. The developer's words were that the editor's tools are *"not
// user-friendly or intuitive"*, and being asked to type the number 3 into a
// box is the plainest example of it in the old toolbar.
//
// In `src/widgets/` because nothing about it is documents-specific: it is
// handed a maximum and reports a size (`CLAUDE.md` §8 — no business rules, no
// SQL).
class TableGridPicker : public QWidget
{
    Q_OBJECT

public:
    explicit TableGridPicker(int maxRows = 8, int maxColumns = 8, QWidget* parent = nullptr);

    QSize sizeHint() const override;

    // What is under the pointer now, for a test to read: (0, 0) when the
    // pointer is outside the grid.
    QSize highlighted() const { return QSize(m_columns, m_rows); }

    // For a test to drive without a mouse.
    void highlight(int rows, int columns);

signals:
    // A size was chosen. Rows and columns are both at least 1.
    void chosen(int rows, int columns);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    // Which cell a point is in, 1-based; (0, 0) when outside.
    QSize cellAt(const QPoint& point) const;

    int m_maxRows    = 8;
    int m_maxColumns = 8;

    // The size under the pointer, 0 when nothing is.
    int m_rows    = 0;
    int m_columns = 0;
};
