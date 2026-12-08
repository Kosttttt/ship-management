#pragma once

#include <QString>
#include <QWidget>

class DocumentLibraryFilterBox;
class DocumentLibrarySelector;
class DocumentLibraryToolbar;
class DocumentLibraryTree;
class QToolButton;

// The **left column** of the Documents screen: the Library drop-down, §3's
// toolbar under it, the one tree, and the ◂ that folds the lot away so a page
// can use the full width (document-library-spec.md §5,
// documents-discoverability-spec.md §3, §6).
//
// It arranges those widgets, folds them, and joins the toolbar to the tree.
// It is not where the drop-down or the tree is made — a drop-down of
// libraries and a tree of documents need a dozen repositories between them,
// and this class needs none. The toolbar it does make, because a toolbar
// needs nothing but the tree beside it.
//
// §6: folding is a **state**, not a splitter dragged to zero. The column
// keeps its labelled button visible and gives itself a narrow maximum width,
// so the splitter beside it takes the room and there is always something left
// to press. The choice is remembered (§5) — which is exactly why a folded
// column must leave a way back: §1 records a fold that was remembered with
// nothing on screen to undo it.
class DocumentLibraryPanel : public QWidget
{
    Q_OBJECT

public:
    // **Takes both widgets into its own layout**, which makes them its
    // children and therefore its to delete — ordinary Qt parent-child
    // ownership (CLAUDE.md §9). So pass widgets made with `new`, never two
    // on the stack.
    DocumentLibraryPanel(DocumentLibrarySelector* selector, DocumentLibraryTree* tree,
                         QWidget* parent = nullptr);

    bool isFolded() const { return m_folded; }

    // §6: the way back, from the strip's own button and from Reset layout.
    void setFoldedByUser(bool folded);

    DocumentLibraryToolbar* toolbar() const { return m_toolbar; }

signals:
    // §3's ⋯ → Reset layout. The splitter belongs to the screen, so this
    // goes up rather than being done here.
    void resetLayoutRequested();

private:
    // Remembered under this name, so "I like the library folded away" lasts
    // (DocumentWidgetState).
    static QString foldKey();

    void setFolded(bool folded);

    // Gives the toolbar the current selection, so every New item names where
    // it would create (§3).
    void updateToolbar();

    DocumentLibraryTree*    m_tree    = nullptr;
    DocumentLibraryToolbar*   m_toolbar   = nullptr;
    DocumentLibraryFilterBox* m_filterBox = nullptr;

    QToolButton* m_foldButton = nullptr;
    QWidget*     m_body       = nullptr;

    // Kept here rather than read back from the body widget, which reports
    // itself invisible until the window is shown.
    bool m_folded = false;
};
