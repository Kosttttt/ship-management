#pragma once

#include <QString>

class QTreeWidget;
class QTreeWidgetItem;

// **Narrowing the library tree to what you typed**
// (documents-editor-redesign-spec.md §8).
//
// One free function's worth of work, in a class of its own rather than inside
// `DocumentLibraryTree`, which was already at the 300-line guideline
// (CLAUDE.md §9). The seam: the tree knows what the library holds and this
// knows which rows to hide.
//
// The rule, which is the whole of §8's first bullet:
//
//  - a row **matches** when its own words contain the text, ignoring case —
//    the words on screen, so the section numbers §4 computes are matched too;
//  - a row **stays** when it matches, or when anything below it matches, so a
//    match is always shown in its place rather than torn out of its folder;
//  - a row with a match below it is expanded, so the match can be seen
//    without opening anything.
//
// Nothing is deleted and nothing is re-read: rows are hidden, so clearing the
// box puts the tree back exactly as it was, including what was expanded.
//
// **It remembers what was typed** (documents-polish-before-import-spec.md
// §5). A reload rebuilds every row, so the filter has to be put back on the
// new ones; without that, adding a section while the box was full showed
// the whole library again with the text still in it. The text was kept by
// DocumentLibraryTree, which meant the tree held a piece of the filter's
// state and the filter did not know what it was filtering.
class DocumentLibraryTreeFilter
{
public:
    // What was typed. An empty or blank text shows every row again.
    void setText(const QString& text) { m_text = text; }

    // Applies it to every row. Called when the text changes and again after
    // every reload, which is why the text lives here.
    void applyToAll(QTreeWidget* tree) const;

    // Applies a text to every row, without remembering it. For a caller
    // with no filter of its own to keep.
    static void apply(QTreeWidget* tree, const QString& text);

private:
    // Hides or shows one row and everything under it; returns whether the
    // row stayed.
    static bool applyTo(QTreeWidgetItem* item, const QString& text);

    QString m_text;
};
