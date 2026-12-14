#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QList>
#include <QStringList>
#include <QWidget>

class QLabel;
class QListWidget;
class QToolButton;

class DocumentRichEdit;

// **"On this page"** (documents-editor-redesign-spec.md §7): the headings of
// the page being read or written, numbered as §4 numbers them, in the right
// column. Clicking one scrolls to it; while editing, the entry the cursor is
// under is the highlighted one.
//
// Why it is worth a panel of its own: a manual section runs to several
// screens, and before this the only way to find the sub-heading you wanted
// was to scroll looking for it. The numbers are the same ones the printed
// output and the library tree show, so "2.1.3" means one place in the
// manual whichever of the three you are looking at.
//
// Nothing here is stored. The headings are read out of the open document
// every time it changes, and the numbers are computed from the page's own
// number (CLAUDE.md §6.7: derived values are never stored).
class DocumentPageOutline : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentPageOutline(QWidget* parent = nullptr);

    // Follows this editor's document from now on. The page number is what
    // §4 continues the heading numbers from — in page 2.1, a Heading 1 is
    // 2.1.1. Empty for a Collection page, which §4 leaves unnumbered.
    //
    // `kind` is the document the reader is in, so the panel's own two
    // sentences can use its word (documents-editor-fixes-spec.md §3.2):
    // sections in a Manual, pages in a Collection. `Unset` where there is
    // no document — the register, a File document, an empty library — and
    // then neither word is used.
    //
    // Passed in rather than remembered, and with no default, so no
    // caller can leave it out and get whatever was set last. That is
    // the mistake §3.2 was fixing in two places at once: the dialog for
    // a new section took its word from a value the add row never set.
    void follow(DocumentRichEdit* editor, const QString& pageNumber, SpaceKind kind);

    // No page, or a page with nothing to outline.
    void clear();

    // The entries as they read, for a test.
    QStringList entries() const;

    // What the panel says when it has no entries to show
    // (documents-editor-fixes-spec.md §2.7). Empty while it is listing
    // headings.
    QString message() const;

    // Which entry is highlighted, or -1.
    int currentEntry() const;

    // §6 of the discoverability spec, as the attachments section does it:
    // this section folds to a labelled strip and the fold is remembered.
    bool isFolded() const { return m_folded; }
    void setFoldedByUser(bool folded);

signals:
    void foldChanged(bool folded);

private:
    // Reads the headings out of the document and rebuilds the list.
    void refresh();

    // Highlights the heading the cursor is in or under.
    void followCursor();

    // The panel's two sentences, in the open document's own word.
    QString invitation() const;  // nothing open yet
    QString nothingHere() const; // open, but no headings in it

    void setFolded(bool folded);

    QToolButton* m_heading = nullptr;
    QWidget*     m_body    = nullptr;
    QListWidget* m_list    = nullptr;

    // Shown instead of the list when there is nothing to list: a page with
    // no headings, or no page at all. An empty box looks like a fault.
    QLabel* m_message = nullptr;

    // The document the reader is in, for those two sentences.
    SpaceKind m_kind = SpaceKind::Unset;

    DocumentRichEdit* m_editor = nullptr;
    QString           m_pageNumber;

    // Where each entry's heading starts in the document, in the same order
    // as the list. The list holds words; this is what a click acts on.
    QList<int> m_positions;

    bool m_folded = false;
};
