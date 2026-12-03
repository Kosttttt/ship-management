#pragma once

#include <QString>
#include <QWidget>

class DocumentLibrarySelector;
class DocumentLibraryTree;
class QToolButton;

// The **left column** of the Documents screen: the Library drop-down above
// the one tree, and the ◂ that folds the pair away so a page can use the full
// width (document-library-spec.md §5).
//
// It arranges two widgets and folds them. It is not where either of them is
// made — a drop-down of libraries and a tree of documents need a dozen
// repositories between them, and this class needs none.
//
// Folding is the same mechanism the Attachments column uses: the column keeps
// its heading row visible and gives itself a narrow maximum width, so the
// splitter beside it takes the room rather than the handle having to be
// dragged. The choice is remembered (§5), which is the whole point of folding
// something you will want folded tomorrow as well.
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

private:
    // Remembered under this name, so "I like the library folded away" lasts
    // (DocumentWidgetState).
    static QString foldKey();

    void setFolded(bool folded);

    QToolButton* m_foldButton = nullptr;
    QWidget*     m_body       = nullptr;

    // Kept here rather than read back from the body widget, which reports
    // itself invisible until the window is shown.
    bool m_folded = false;
};
