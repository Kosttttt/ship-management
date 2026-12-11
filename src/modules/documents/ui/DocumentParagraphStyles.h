#pragma once

#include <QList>
#include <QString>
#include <QStringList>

class QTextCursor;
class QTextDocument;
class QTextEdit;

// **Normal, Heading 1–3 and Caption** (documents-editor-redesign-spec.md §3,
// §4).
//
// Applying a style, and working out which style the cursor is in, in one
// place — because the two have to agree. The style drop-down shows what the
// cursor is in, and the drop-down was wrong whenever these two rules drifted
// apart.
//
// **How a heading is stored**, which §5 asks to be chosen deliberately and
// written down: `QTextBlockFormat::setHeadingLevel()`, which Qt writes as a
// real `<h1>`…`<h3>` element and reads back again. The editor's HTML loses
// custom properties — anything put in with `QTextFormat::setProperty()` on a
// made-up id is gone after `toHtml()` → `setHtml()` — so a heading marked
// that way would survive on screen and vanish on save.
//
// The toolbar before this round guessed the level from the font size relative
// to the body text. That guessed wrong for any page whose body font differed
// from the one running, and it gave §4 nothing to count: a numbered heading
// needs to know it is a heading, not that it is 1.35 times as big as its
// neighbours.
//
// A Caption has no heading element in HTML, so it is italic, smaller and
// centred — three things the HTML does keep — and is recognised by all three
// together, which ordinary text is very unlikely to be by accident.
namespace DocumentParagraphStyles {

enum class Style {
    Normal = 0,
    Heading1 = 1,
    Heading2 = 2,
    Heading3 = 3,
    Caption = 4,
};

// The names for the drop-down, in Style's own order.
QStringList names();

// Applies the style to the paragraph the cursor is in: its existing text,
// its block character format (what an empty paragraph types in) and the
// editor's current format, so a heading chosen on an empty line looks like
// one at once (documents-editor-fixes-spec.md §2.2).
void apply(QTextEdit* editor, Style style);

// Puts a document that has become completely empty back to Normal
// (documents-editor-fixes-spec.md §2.6). Select all, Delete and type used to
// go on producing headings, because the one paragraph Qt leaves behind keeps
// the format of what was deleted.
void normaliseEmptyDocument(QTextEdit* editor);

// What the cursor is in.
Style styleAt(const QTextCursor& cursor);

// **The heading levels of a whole page, in the order they appear** — what
// §4's numbering counts, and what §7's outline lists. 1, 2 or 3 per heading;
// Normal and Caption paragraphs are not headings and are not included.
QList<int> headingLevelsIn(const QTextDocument* document);

// The text of those same headings, in the same order, so the outline can show
// a number against a name.
QStringList headingTitlesIn(const QTextDocument* document);

// Where each of those headings starts, in the same order
// (documents-editor-redesign-spec.md §7): what the outline scrolls to, and
// what tells it which heading the cursor is under.
QList<int> headingPositionsIn(const QTextDocument* document);

} // namespace DocumentParagraphStyles
