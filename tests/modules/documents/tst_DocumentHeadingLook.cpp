#include "DocumentTestSupport.h"

#include "modules/documents/data/DocumentImageStore.h"
#include "modules/documents/ui/DocumentParagraphStyles.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QTextBlock>
#include <QTextEdit>
#include <QTextCursor>
#include <QtTest>

using namespace DocumentTestSupport;

// **A heading has to look like a heading while it is being written**
// (documents-editor-fixes-spec.md §2.2, §2.6).
//
// Step 5 set the paragraph's heading level, which is what the outline and the
// numbering count, and merged a bold, larger character format over the
// paragraph's existing text. On an empty paragraph — which is every heading
// at the moment it is chosen — there *is* no existing text, so the character
// format went nowhere. The style box said "Heading 1", the outline listed it,
// and the words came out the size of body text. Only a save and a reload made
// it look right, because the stored `<h1>` is rendered by Qt on the way back
// in.
//
// Somebody writing a manual cannot see the structure of what they are
// writing. These tests hold the editor to showing it at once, and to showing
// the same thing before and after the round trip through HTML.
// A plain QTextEdit rather than DocumentRichEdit: what is on trial is how a
// style is applied to a paragraph, which is DocumentParagraphStyles alone.
// The editor, Preview and the reading view all render the same HTML, so the
// round-trip case below is what speaks for all three.
class TestDocumentHeadingLook : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §2.2: "Heading 1/2/3 must look like headings immediately (size and
    // weight)".
    void choosingAHeadingOnAnEmptyParagraphStylesWhatIsTypedNext();
    void choosingAHeadingOnAParagraphWithTextStylesThatText();
    void theThreeLevelsAreDifferentSizes();

    // §2.2: "the same as after a reload".
    void aHeadingLooksTheSameAfterTheHtmlRoundTrip();

    // Normal has to undo all of it, or a heading turned back into body text
    // would stay bold and large.
    void goingBackToNormalUndoesTheWeightAndTheSize();

    // §2.6: "Ctrl+A, Delete, type → the text is Heading 2. An empty page
    // starts as Normal."
    void clearingThePageLeavesTheNextParagraphNormal();
    void clearingASingleHeadingLeavesItNormal();

private:
    // The character format a reader would see for the text of `block`.
    static QTextCharFormat formatOfTextIn(const QTextBlock& block);
    static double          bodyPointSize(const QTextDocument* document);

    QSqlDatabase& database()
    {
        m_database = QSqlDatabase::database(m_connectionName);
        return m_database;
    }

    QSqlDatabase m_database;
    QString      m_connectionName;
};

void TestDocumentHeadingLook::init()
{
    m_connectionName = QStringLiteral("headinglook_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentHeadingLook::cleanup()
{
    closeDatabase(m_connectionName);
}

QTextCharFormat TestDocumentHeadingLook::formatOfTextIn(const QTextBlock& block)
{
    // The first fragment if there is text, otherwise the format the block
    // will give to whatever is typed into it. A reader sees the first; a
    // writer about to type sees the second.
    for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
        if (it.fragment().isValid() && !it.fragment().text().isEmpty()) {
            return it.fragment().charFormat();
        }
    }
    return block.charFormat();
}

double TestDocumentHeadingLook::bodyPointSize(const QTextDocument* document)
{
    const double size = document->defaultFont().pointSizeF();
    return size > 0 ? size : 10.0;
}

void TestDocumentHeadingLook::choosingAHeadingOnAnEmptyParagraphStylesWhatIsTypedNext()
{
    QTextEdit editor;
    editor.setHtml(QStringLiteral("<p></p>"));

    DocumentParagraphStyles::apply(&editor, DocumentParagraphStyles::Style::Heading1);
    QTest::keyClicks(&editor, QStringLiteral("Purpose"));

    const QTextBlock  block  = editor.document()->firstBlock();
    const QTextCharFormat text = formatOfTextIn(block);

    QCOMPARE(block.text(), QStringLiteral("Purpose"));
    QCOMPARE(block.blockFormat().headingLevel(), 1);
    QCOMPARE(text.fontWeight(), int(QFont::Bold));
    QVERIFY2(text.fontPointSize() > bodyPointSize(editor.document()),
             qPrintable(QStringLiteral("heading %1 pt, body %2 pt")
                            .arg(text.fontPointSize())
                            .arg(bodyPointSize(editor.document()))));
}

void TestDocumentHeadingLook::choosingAHeadingOnAParagraphWithTextStylesThatText()
{
    QTextEdit editor;
    editor.setHtml(QStringLiteral("<p>Responsibilities</p>"));

    QTextCursor cursor = editor.textCursor();
    cursor.movePosition(QTextCursor::Start);
    editor.setTextCursor(cursor);

    DocumentParagraphStyles::apply(&editor, DocumentParagraphStyles::Style::Heading2);

    const QTextCharFormat text = formatOfTextIn(editor.document()->firstBlock());
    QCOMPARE(text.fontWeight(), int(QFont::Bold));
    QVERIFY(text.fontPointSize() > bodyPointSize(editor.document()));
}

void TestDocumentHeadingLook::theThreeLevelsAreDifferentSizes()
{
    QList<double> sizes;
    for (int level = 1; level <= 3; ++level) {
        QTextEdit editor;
        editor.setHtml(QStringLiteral("<p></p>"));
        DocumentParagraphStyles::apply(
            &editor, static_cast<DocumentParagraphStyles::Style>(level));
        QTest::keyClicks(&editor, QStringLiteral("Heading"));
        sizes.append(formatOfTextIn(editor.document()->firstBlock()).fontPointSize());
    }

    QVERIFY2(sizes.at(0) > sizes.at(1), qPrintable(QStringLiteral("%1 vs %2")
                                                       .arg(sizes.at(0))
                                                       .arg(sizes.at(1))));
    QVERIFY(sizes.at(1) > sizes.at(2));
}

void TestDocumentHeadingLook::aHeadingLooksTheSameAfterTheHtmlRoundTrip()
{
    QTextEdit editor;
    editor.setHtml(QStringLiteral("<p></p>"));
    DocumentParagraphStyles::apply(&editor, DocumentParagraphStyles::Style::Heading1);
    QTest::keyClicks(&editor, QStringLiteral("Purpose"));

    const QTextCharFormat before = formatOfTextIn(editor.document()->firstBlock());

    QTextEdit reopened;
    reopened.setHtml(editor.toHtml());
    const QTextBlock      block = reopened.document()->firstBlock();
    const QTextCharFormat after = formatOfTextIn(block);

    QCOMPARE(block.text(), QStringLiteral("Purpose"));
    QCOMPARE(block.blockFormat().headingLevel(), 1);
    QCOMPARE(after.fontWeight(), before.fontWeight());

    // §2.2 asks for "the same as after a reload", so the sizes must agree,
    // not merely both be large. A point either way is rounding in the HTML.
    QVERIFY2(qAbs(after.fontPointSize() - before.fontPointSize()) < 1.0,
             qPrintable(QStringLiteral("%1 pt on screen, %2 pt after a reload")
                            .arg(before.fontPointSize())
                            .arg(after.fontPointSize())));
}

void TestDocumentHeadingLook::goingBackToNormalUndoesTheWeightAndTheSize()
{
    QTextEdit editor;
    editor.setHtml(QStringLiteral("<p></p>"));
    DocumentParagraphStyles::apply(&editor, DocumentParagraphStyles::Style::Heading1);
    QTest::keyClicks(&editor, QStringLiteral("Purpose"));

    QTextCursor cursor = editor.textCursor();
    cursor.movePosition(QTextCursor::Start);
    editor.setTextCursor(cursor);
    DocumentParagraphStyles::apply(&editor, DocumentParagraphStyles::Style::Normal);

    const QTextCharFormat text = formatOfTextIn(editor.document()->firstBlock());
    QCOMPARE(editor.document()->firstBlock().blockFormat().headingLevel(), 0);
    QCOMPARE(text.fontWeight(), int(QFont::Normal));
    QCOMPARE(text.fontPointSize(), bodyPointSize(editor.document()));
}

void TestDocumentHeadingLook::clearingThePageLeavesTheNextParagraphNormal()
{
    // The real editor here, not a bare QTextEdit: "an empty page starts as
    // Normal" is a rule about the page the writer is in, and it is the
    // editor that has to keep it.
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    editor.setHtml(QStringLiteral("<h1>Purpose</h1><p>Some text.</p><h2>Scope</h2>"));

    editor.selectAll();
    QTest::keyClick(&editor, Qt::Key_Delete);
    QTest::keyClicks(&editor, QStringLiteral("Starting again"));

    const QTextBlock block = editor.document()->firstBlock();
    QCOMPARE(block.text(), QStringLiteral("Starting again"));
    QCOMPARE(block.blockFormat().headingLevel(), 0);
    QCOMPARE(DocumentParagraphStyles::styleAt(editor.textCursor()),
             DocumentParagraphStyles::Style::Normal);

    const QTextCharFormat text = formatOfTextIn(block);
    QCOMPARE(text.fontWeight(), int(QFont::Normal));
    QCOMPARE(text.fontPointSize(), bodyPointSize(editor.document()));
}

void TestDocumentHeadingLook::clearingASingleHeadingLeavesItNormal()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    editor.setHtml(QStringLiteral("<h2>Scope</h2>"));

    editor.selectAll();
    QTest::keyClick(&editor, Qt::Key_Delete);
    QTest::keyClicks(&editor, QStringLiteral("Plain"));

    QCOMPARE(editor.document()->firstBlock().blockFormat().headingLevel(), 0);
    QCOMPARE(formatOfTextIn(editor.document()->firstBlock()).fontWeight(), int(QFont::Normal));
}

QTEST_MAIN(TestDocumentHeadingLook)
#include "tst_DocumentHeadingLook.moc"
