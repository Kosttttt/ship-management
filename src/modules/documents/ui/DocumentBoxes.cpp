#include "modules/documents/ui/DocumentBoxes.h"

#include <QAction>
#include <QCoreApplication>
#include <QMenu>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocumentFragment>
#include <QTextEdit>
#include <QTextTable>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentBoxes", text);
}

// The fills, which are what the kind is read back from. Kept apart from the
// edges so that a near-white fill cannot be confused with the page.
constexpr int kBorderWidth = 2;

// How far apart two fills are, as the sum of their three channels.
int colourDistance(const QColor& left, const QColor& right)
{
    return qAbs(left.red() - right.red()) + qAbs(left.green() - right.green())
           + qAbs(left.blue() - right.blue());
}

// **The nearest of the three fills, not the first one close enough.**
//
// Written as "within 12 of each channel" first, which was wrong and
// tst_DocumentBoxes caught it: the three light fills are close to each
// other, and light red (253, 236, 236) is within 12 of light amber
// (253, 246, 227) on every channel. Every Caution read back as a Warning.
//
// So the kind is whichever fill is nearest, and only when it is near
// enough to be that fill at all. The three are at least 19 apart by this
// measure, so the nearest is never in doubt, and 12 still allows for a
// shade shifted by a theme or by a paste.
const int kFurthestFillMatch = 12;

QTextTableFormat formatFor(DocumentBoxes::Kind kind)
{
    QTextTableFormat format;
    format.setBorder(kBorderWidth);
    format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
    format.setBorderBrush(DocumentBoxes::edgeColour(kind));
    format.setBackground(DocumentBoxes::fillColour(kind));
    format.setCellPadding(6);
    format.setCellSpacing(0);
    format.setMargin(6);

    // **The full text width, however short the text**
    // (documents-editor-fixes-spec.md §3.3). A one-cell table sizes itself
    // to its contents, so "Check the valve." came out as a small box
    // floating at the left of the page while "Do not open the manhole until
    // the space has been certified gas-free" filled the line — the same kind
    // of warning looking like two different things. A warning in a manual is
    // a band across the page, and its width says nothing about how many
    // words are in it.
    format.setWidth(QTextLength(QTextLength::PercentageLength, 100));
    return format;
}

} // namespace

QString DocumentBoxes::label(Kind kind)
{
    switch (kind) {
    case Kind::Warning:
        return translated("Warning");
    case Kind::Caution:
        return translated("Caution");
    case Kind::Note:
        return translated("Note");
    }
    return QString();
}

QColor DocumentBoxes::edgeColour(Kind kind)
{
    switch (kind) {
    case Kind::Warning:
        return QColor(200, 30, 30); // red
    case Kind::Caution:
        return QColor(199, 134, 12); // amber
    case Kind::Note:
        return QColor(38, 110, 190); // blue
    }
    return QColor();
}

QColor DocumentBoxes::fillColour(Kind kind)
{
    switch (kind) {
    case Kind::Warning:
        return QColor(253, 236, 236); // light red
    case Kind::Caution:
        return QColor(253, 246, 227); // light amber
    case Kind::Note:
        return QColor(234, 243, 252); // light blue
    }
    return QColor();
}

void DocumentBoxes::insert(QTextEdit* editor, Kind kind)
{
    if (editor == nullptr) {
        return;
    }

    QTextCursor cursor = editor->textCursor();

    // Selecting a sentence and pressing Warning should box that sentence
    // rather than put an empty box beside it.
    const QString selected = cursor.selectedText();
    cursor.beginEditBlock();
    if (!selected.isEmpty()) {
        cursor.removeSelectedText();
    }

    QTextTable* table = cursor.insertTable(1, 1, formatFor(kind));
    QTextCursor inside = table->cellAt(0, 0).firstCursorPosition();

    // §5: the label is written by the editor, in bold, and the reader's own
    // words follow it. It is part of the cell's text because that is the only
    // place a QTextDocument has to put it — but the **kind** is read from the
    // colours, not from this text, so editing or deleting the word "Warning"
    // cannot turn a warning into something else.
    QTextCharFormat labelFormat;
    labelFormat.setFontWeight(QFont::Bold);
    labelFormat.setForeground(edgeColour(kind));
    inside.insertText(label(kind) + QStringLiteral(": "), labelFormat);

    QTextCharFormat bodyFormat;
    bodyFormat.setFontWeight(QFont::Normal);
    bodyFormat.setForeground(editor->palette().color(QPalette::Text));
    inside.setCharFormat(bodyFormat);
    if (!selected.isEmpty()) {
        inside.insertText(selected, bodyFormat);
    }
    cursor.endEditBlock();

    editor->setTextCursor(inside);
    editor->setFocus();
}

QTextTable* DocumentBoxes::boxAt(const QTextCursor& cursor, Kind* kind)
{
    QTextTable* table = cursor.currentTable();
    if (table == nullptr) {
        return nullptr;
    }

    // One cell and one of the three fills: an ordinary table the reader
    // inserted from the toolbar is not a box, and must not be offered Change
    // kind.
    if (table->rows() != 1 || table->columns() != 1) {
        return nullptr;
    }

    const QColor fill = table->format().background().color();

    Kind nearest  = Kind::Warning;
    int  distance = -1;
    for (Kind candidate : {Kind::Warning, Kind::Caution, Kind::Note}) {
        const int howFar = colourDistance(fill, fillColour(candidate));
        if (distance < 0 || howFar < distance) {
            distance = howFar;
            nearest  = candidate;
        }
    }
    if (distance > kFurthestFillMatch) {
        return nullptr; // an ordinary one-cell table, not a box
    }
    if (kind != nullptr) {
        *kind = nearest;
    }
    return table;
}

void DocumentBoxes::changeKind(QTextEdit* editor, Kind kind)
{
    if (editor == nullptr) {
        return;
    }
    Kind        was   = Kind::Note;
    QTextTable* table = boxAt(editor->textCursor(), &was);
    if (table == nullptr || was == kind) {
        return;
    }

    QTextCursor cursor = editor->textCursor();
    cursor.beginEditBlock();
    table->setFormat(formatFor(kind));

    // The drawn label has to change with the kind, and it is the first
    // fragment of the cell. Replaced by length rather than by searching, so
    // a box whose text happens to contain the word "Warning" is untouched.
    QTextCursor start = table->cellAt(0, 0).firstCursorPosition();
    const QString oldLabel = label(was) + QStringLiteral(": ");
    start.setPosition(start.position() + oldLabel.length(), QTextCursor::KeepAnchor);
    if (start.selectedText() == oldLabel) {
        QTextCharFormat labelFormat;
        labelFormat.setFontWeight(QFont::Bold);
        labelFormat.setForeground(edgeColour(kind));
        start.insertText(label(kind) + QStringLiteral(": "), labelFormat);
    }
    cursor.endEditBlock();
    editor->setFocus();
}

void DocumentBoxes::remove(QTextEdit* editor)
{
    if (editor == nullptr) {
        return;
    }
    Kind        kind  = Kind::Note;
    QTextTable* table = boxAt(editor->textCursor(), &kind);
    if (table == nullptr) {
        return;
    }

    // §5: "removing keeps the text". The reader's own words come out as a
    // paragraph where the box was; the drawn label goes, because it was never
    // theirs.
    QTextCursor inside = table->cellAt(0, 0).firstCursorPosition();
    inside.setPosition(table->cellAt(0, 0).lastCursorPosition().position(),
                       QTextCursor::KeepAnchor);
    QString text = inside.selection().toPlainText();

    const QString drawnLabel = label(kind) + QStringLiteral(": ");
    if (text.startsWith(drawnLabel)) {
        text = text.mid(drawnLabel.length());
    }

    QTextCursor cursor(editor->document());
    cursor.beginEditBlock();
    cursor.setPosition(table->firstPosition() - 1);
    cursor.setPosition(table->lastPosition() + 1, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    cursor.insertText(text);
    cursor.endEditBlock();

    editor->setFocus();
}

void DocumentBoxes::addItemsTo(QMenu* menu, QTextEdit* editor)
{
    if (menu == nullptr || editor == nullptr) {
        return;
    }
    Kind kind = Kind::Note;
    if (boxAt(editor->textCursor(), &kind) == nullptr) {
        return;
    }

    menu->addSeparator();

    // §5: "Change kind" — the two it is not, because changing a warning into
    // a warning is not an action.
    QMenu* change = menu->addMenu(translated("Change this box to"));
    change->setObjectName(QStringLiteral("changeBoxKindMenu"));
    for (Kind candidate : {Kind::Warning, Kind::Caution, Kind::Note}) {
        if (candidate == kind) {
            continue;
        }
        QAction* action = change->addAction(label(candidate));
        action->setObjectName(
            QStringLiteral("changeBoxTo%1Action").arg(label(candidate)));
        QObject::connect(action, &QAction::triggered, editor,
                         [editor, candidate] { changeKind(editor, candidate); });
    }

    QAction* removeBox = menu->addAction(translated("Remove box, keep the text"));
    removeBox->setObjectName(QStringLiteral("removeBoxAction"));
    QObject::connect(removeBox, &QAction::triggered, editor, [editor] { remove(editor); });
}
