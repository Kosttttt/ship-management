#pragma once

#include <QList>
#include <QObject>

class DocumentRichEdit;
class QAction;
class QMenu;
class QPoint;
class QWidget;

// **The table tools, which appear only when the cursor is in a table**
// (documents-editor-redesign-spec.md §3).
//
//     insert row above │ insert row below │ insert column left │
//     insert column right │ delete row │ delete column │ delete table │
//     header row on/off
//
// What this replaces: four buttons — `+Row −Row +Col −Col` — that sat in the
// main toolbar all the time, did nothing at all unless the cursor happened to
// be in a table, and said nothing about why. §3 retires them.
//
// The same items appear in two places, built once here: a small bar that
// shows itself under the main toolbar while the cursor is in a table, and the
// editor's right-click menu. Two routes to one set of QActions, so the two
// can never offer different things.
//
// Everything acts on the table the cursor is in, through QTextTable's own
// API. Nothing here knows what a page or a revision is.
class DocumentTableTools : public QObject
{
    Q_OBJECT

public:
    DocumentTableTools(DocumentRichEdit* editor, QWidget* parent);

    // The bar to put under the main toolbar. Hidden until the cursor is in a
    // table, which it watches for itself.
    QWidget* bar() const { return m_bar; }

    // The same items, for the editor's context menu. The menu is filled on
    // each right-click, because "header row on/off" has to show the state of
    // the table under the pointer.
    void addItemsTo(QMenu* menu);

    // Whether the cursor is in a table now — what the bar's visibility
    // follows, exposed for a test.
    bool inTable() const;

    // **Reading mode keeps the bar away** even when the cursor is in a
    // table (documents-polish-before-import-spec.md §3). Asked for here
    // rather than hidden from outside, because followCursor() runs on
    // every cursor move and would put it straight back.
    void setSuppressed(bool suppressed);

private:
    void followCursor();

    // §3: reading mode is on, so the bar stays away whatever the cursor does.
    bool m_suppressed = false;


    // Each acts on the table the cursor is in and does nothing when there is
    // none, so an item that somehow stayed enabled cannot crash.
    void insertRow(bool above);
    void insertColumn(bool left);
    void deleteRow();
    void deleteColumn();
    void deleteTable();
    void toggleHeaderRow();

    DocumentRichEdit* m_editor = nullptr;
    QWidget*          m_bar    = nullptr;

    QAction* m_rowAbove    = nullptr;
    QAction* m_rowBelow    = nullptr;
    QAction* m_columnLeft  = nullptr;
    QAction* m_columnRight = nullptr;
    QAction* m_deleteRow   = nullptr;
    QAction* m_deleteColumn = nullptr;
    QAction* m_deleteTable  = nullptr;
    QAction* m_headerRow    = nullptr;
};
