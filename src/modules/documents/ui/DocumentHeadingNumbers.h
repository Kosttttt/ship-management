#pragma once

#include <QStringList>
#include <QTextCursor>
#include <QWidget>

class DocumentRichEdit;
class QTextBlock;

// **The computed number in front of a heading**
// (documents-editor-fixes-spec.md §3.1).
//
// In section 1 of a manual, a Heading 1 reads "1.1 Purpose" and a Heading 2
// under it "1.1.1". The outline in the right-hand column already said so;
// the page itself did not, so the writer could see the structure of what
// they were writing only by looking somewhere else.
//
// **Drawn, never typed and never stored** — step 5 §4's rule, which is
// `CLAUDE.md` §6.7 applied to section numbers: a number written into the
// text goes wrong the moment a section moves, and two sections with the same
// typed number is exactly the fault a controlled manual must not have.
//
// That rules out every way of putting the number *in* the document. The
// draft is saved as the editor's own HTML, so a block indent, a list format
// or an inserted character would all be written to the database on the next
// autosave. So this is a strip beside the text — the same arrangement as the
// line numbers of a code editor — painted from the heading levels of the
// document as they are now. Nothing is stored, the cursor cannot reach it,
// selecting the page and copying it does not pick the numbers up, and
// renumbering is simply the next repaint.
//
// It belongs to the editor, scrolls with it, and so serves the writing view,
// the reading view and Preview at once, because all three are the same
// widget. Printed output (step 7) will need the same numbers and should ask
// DocumentNumbering for them exactly as this does.
class DocumentHeadingNumbers : public QWidget
{
    Q_OBJECT

public:
    // Becomes a child of `editor` and keeps itself in place beside it.
    explicit DocumentHeadingNumbers(DocumentRichEdit* editor);

    // The page's own number, which §4 continues from: in page 2.1 a
    // Heading 1 is 2.1.1. Empty for a Collection page, which §4 leaves
    // unnumbered — and then nothing is drawn and no room is taken.
    void setPageNumber(const QString& number);

    // How wide the strip has to be for the numbers this page holds. Zero
    // when there is nothing to number.
    int widthNeeded() const;

    // **The number of the heading the cursor is in** — the nearest heading
    // at or above it (documents-polish-before-import-spec.md §2). Empty
    // when the cursor is above the first heading, or when the page is not
    // numbered at all, and then Copy reference cites the page itself.
    QString numberAt(const QTextCursor& cursor) const;

    // Moves the strip to the left edge of the text column, which reading
    // mode shifts inwards (documents-polish-before-import-spec.md §3).
    // Position only — the width is whatever was last reserved, and asking
    // for it again here would call back into the editor.
    void reposition();

    // The numbers against the headings, top to bottom — what is painted,
    // for a test and for whatever prints the page later.
    QStringList numbers() const;

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    // Puts the strip where it belongs and asks the editor to leave room for
    // it. Called whenever the page, its size or its scroll position change.
    void layOut();

    DocumentRichEdit* m_editor = nullptr;
    QString           m_pageNumber;
};
