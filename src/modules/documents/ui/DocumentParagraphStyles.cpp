#include "modules/documents/ui/DocumentParagraphStyles.h"

#include <QCoreApplication>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentParagraphStyles", text);
}

// Heading sizes as multiples of the body text, so a page looks the same
// whatever font the program is running with — rather than fixed point sizes,
// which go wrong the moment the default changes.
constexpr double kHeading1Scale = 1.6;
constexpr double kHeading2Scale = 1.35;
constexpr double kHeading3Scale = 1.15;
constexpr double kCaptionScale  = 0.9;

double bodySize(const QTextDocument* document)
{
    const double size = document->defaultFont().pointSizeF();
    return size > 0 ? size : 10.0;
}

} // namespace

QStringList DocumentParagraphStyles::names()
{
    return {translated("Normal"), translated("Heading 1"), translated("Heading 2"),
            translated("Heading 3"), translated("Caption")};
}

void DocumentParagraphStyles::apply(QTextEdit* editor, Style style)
{
    if (editor == nullptr) {
        return;
    }

    const double body = bodySize(editor->document());

    const QTextCursor original = editor->textCursor();

    QTextCursor cursor = original;
    cursor.beginEditBlock();

    // The whole paragraph: a style is a property of the paragraph, so
    // applying one with half a word selected still restyles the paragraph.
    //
    // Start and end of the block rather than BlockUnderCursor, which reaches
    // back over the separator into the paragraph before and would restyle
    // its last character.
    cursor.movePosition(QTextCursor::StartOfBlock);
    cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);

    QTextBlockFormat block = cursor.blockFormat();
    QTextCharFormat  text;

    switch (style) {
    case Style::Heading1:
    case Style::Heading2:
    case Style::Heading3: {
        const int level = static_cast<int>(style);
        block.setHeadingLevel(level);
        block.setAlignment(Qt::AlignLeft);
        text.setFontWeight(QFont::Bold);
        text.setFontItalic(false);
        text.setFontPointSize(body
                              * (level == 1 ? kHeading1Scale
                                            : level == 2 ? kHeading2Scale : kHeading3Scale));
        break;
    }
    case Style::Caption:
        // Not a heading: a caption under a picture is not part of the
        // structure and must not be numbered or appear in the outline.
        block.setHeadingLevel(0);
        block.setAlignment(Qt::AlignHCenter);
        text.setFontWeight(QFont::Normal);
        text.setFontItalic(true);
        text.setFontPointSize(body * kCaptionScale);
        break;
    case Style::Normal:
        // A fresh format with everything set, which is what "no longer a
        // heading" has to mean: clearing only the size would leave it bold.
        block.setHeadingLevel(0);
        block.setAlignment(Qt::AlignLeft);
        text.setFontWeight(QFont::Normal);
        text.setFontItalic(false);
        text.setFontPointSize(body);
        break;
    }

    cursor.setBlockFormat(block);

    // **Three places, not one** (documents-editor-fixes-spec.md §2.2).
    //
    // mergeCharFormat styles the text that is already in the paragraph. A
    // heading is almost always chosen on an *empty* paragraph, where there
    // is no such text and that call therefore did nothing at all: the
    // heading level was set, so the style box and the outline both said
    // "Heading 1", and the words came out the size of body text until the
    // page was saved and read back. So the block's own character format is
    // set too — that is what an empty paragraph gives to whatever is typed
    // into it — and the editor's current format with it, so that typing
    // continues in the style without having to click away and back.
    cursor.mergeCharFormat(text);
    cursor.mergeBlockCharFormat(text);
    cursor.endEditBlock();

    editor->setTextCursor(original);
    editor->mergeCurrentCharFormat(text);
    editor->setFocus();
}

DocumentParagraphStyles::Style DocumentParagraphStyles::styleAt(const QTextCursor& cursor)
{
    const QTextBlock block = cursor.block();
    if (!block.isValid()) {
        return Style::Normal;
    }

    // The heading element decides, because that is what the HTML keeps.
    const int level = block.blockFormat().headingLevel();
    if (level >= 1 && level <= 3) {
        return static_cast<Style>(level);
    }

    // A Caption is italic, centred and smaller — all three, so that an
    // italic sentence in an ordinary paragraph is not mistaken for one.
    const bool centred = block.blockFormat().alignment().testFlag(Qt::AlignHCenter);
    if (centred && !block.text().isEmpty()) {
        const QTextCharFormat format = block.charFormat();
        const double          body   = bodySize(block.document());
        const double          size = format.fontPointSize() > 0 ? format.fontPointSize() : body;
        if (format.fontItalic() && size < body) {
            return Style::Caption;
        }
    }
    return Style::Normal;
}

QList<int> DocumentParagraphStyles::headingLevelsIn(const QTextDocument* document)
{
    QList<int> levels;
    if (document == nullptr) {
        return levels;
    }
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        const int level = block.blockFormat().headingLevel();
        if (level >= 1 && level <= 3) {
            levels.append(level);
        }
    }
    return levels;
}

QStringList DocumentParagraphStyles::headingTitlesIn(const QTextDocument* document)
{
    QStringList titles;
    if (document == nullptr) {
        return titles;
    }
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        const int level = block.blockFormat().headingLevel();
        if (level >= 1 && level <= 3) {
            titles.append(block.text());
        }
    }
    return titles;
}

QList<int> DocumentParagraphStyles::headingPositionsIn(const QTextDocument* document)
{
    // The same walk as headingLevelsIn, reporting where each heading starts
    // rather than how deep it is. §7's outline needs both: the levels to
    // number the entries and the positions to scroll to one and to tell
    // which heading the cursor is under.
    QList<int> positions;
    if (document == nullptr) {
        return positions;
    }
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        const int level = block.blockFormat().headingLevel();
        if (level >= 1 && level <= 3) {
            positions.append(block.position());
        }
    }
    return positions;
}

void DocumentParagraphStyles::normaliseEmptyDocument(QTextEdit* editor)
{
    // **An empty page starts as Normal** (documents-editor-fixes-spec.md
    // §2.6). Select all and Delete leaves one paragraph behind, and that
    // paragraph keeps the format of whatever was last there — so clearing a
    // page that ended in a Heading 2 and typing again gave a Heading 2, with
    // nothing on screen to say so.
    //
    // Only when the page holds no text at all, so this can never undo a
    // style the writer chose: a document with one empty heading in it is a
    // document somebody is in the middle of writing.
    if (editor == nullptr || !editor->document()->isEmpty()) {
        return;
    }

    const QTextBlock block = editor->document()->firstBlock();
    if (block.blockFormat().headingLevel() == 0
        && block.charFormat().fontWeight() == QFont::Normal
        && !block.charFormat().fontItalic()) {
        return; // already plain; nothing to announce or undo
    }

    apply(editor, Style::Normal);
}
