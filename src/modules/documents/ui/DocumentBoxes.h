#pragma once

#include <QColor>
#include <QString>

class QMenu;
class QTextCursor;
class QTextEdit;
class QTextTable;

// **Warning, Caution and Note** (documents-editor-redesign-spec.md §5): the
// three standard boxes of a procedure.
//
// | Box     | Look                   | Meaning                            |
// |---------|------------------------|------------------------------------|
// | Warning | red edge, light red    | danger to people                   |
// | Caution | amber edge, light amber| danger to equipment / environment  |
// | Note    | blue edge, light blue  | information                        |
//
// **How a box is stored, and why** — §5 asks for the representation to be
// chosen deliberately, proved by a round-trip test, and recorded here.
//
// A box is a **one-cell table** whose background and border carry its kind.
// The alternative, and the obvious first idea, was a frame or a table with
// `QTextFormat::setProperty()` holding the kind. That does not work: the
// editor's HTML is the storage format, and a custom property is **dropped by
// `toHtml()`**. Measured, not assumed — a 1×1 table was written out and read
// back:
//
//     table survived: 1
//     border: 2  borderBrush: #c81e1e  background: #fdecec
//     custom property kept: 0
//
// So the kind is read back from the background colour, which HTML does keep.
// tst_DocumentBoxes holds that same round trip as a test.
//
// A one-cell table also gives the three things a box needs for nothing: it
// survives Word paste (Word's own boxes are tables), its text is ordinary
// text so search indexing and Compare see it, and it renders identically in
// the editor, in Preview and in the reading view, because all three are the
// same widget.
namespace DocumentBoxes {

enum class Kind { Warning, Caution, Note };

// The drawn label — §5: "The box's label ('Warning') is drawn, not typed."
// The reader never types it and cannot leave it out.
QString label(Kind kind);

// §5's colours. The fill is what identifies the kind on the way back in, so
// the three must stay distinct.
QColor edgeColour(Kind kind);
QColor fillColour(Kind kind);

// Puts an empty box at the cursor and leaves the cursor inside it, ready to
// type. Any selected text is moved into the box, because selecting a sentence
// and pressing Warning should box that sentence.
void insert(QTextEdit* editor, Kind kind);

// The box the cursor is in, if it is in one.
QTextTable* boxAt(const QTextCursor& cursor, Kind* kind = nullptr);

// §5: "Change kind ... from right-click."
void changeKind(QTextEdit* editor, Kind kind);

// §5: "or remove the box from right-click (removing keeps the text)."
void remove(QTextEdit* editor);

// §5's right-click items: Change kind → the other two kinds, and Remove
// box. Added only when the cursor is in a box, so an ordinary paragraph's
// menu is not padded with things that would do nothing.
void addItemsTo(QMenu* menu, QTextEdit* editor);

} // namespace DocumentBoxes
