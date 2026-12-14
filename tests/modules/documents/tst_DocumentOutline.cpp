#include "DocumentTestSupport.h"

#include "modules/documents/data/DocumentImageStore.h"
#include "modules/documents/ui/DocumentDetailView.h"
#include "modules/documents/ui/DocumentPageOutline.h"
#include "modules/documents/ui/DocumentParagraphStyles.h"
#include "modules/documents/ui/DocumentRichEdit.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QListWidget>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QToolButton>
#include <QtTest>

using namespace DocumentTestSupport;

// **"On this page"** (documents-editor-redesign-spec.md §7): the page's
// numbered headings in the right column, clicking one scrolls to it, and the
// highlighted entry follows the cursor.
//
// A section of a manual runs to several screens; before this the only way to
// find the sub-heading you wanted was to scroll looking for it. The numbers
// are §4's, computed from the page's own number, so "2.1.3" means the same
// place here, in the tree and in the printed output.
class TestDocumentOutline : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theOutlineListsThePagesHeadings();
    void theHeadingsAreNumberedFromThePageNumber();
    void aPageWithNoHeadingsSaysSoRatherThanShowingAnEmptyBox();
    void theOutlineFollowsTheCursor();
    void clickingAnEntryMovesTheCursorToThatHeading();
    void theOutlineChangesWithTheText();
    void aCollectionPageNumbersItsHeadingsWithinThePage();
    void theSectionFoldsAndTheFoldIsRemembered();

    // documents-editor-fixes-spec.md §2.7: the outline went on listing the
    // last page it saw after the middle column had moved to something that
    // is not a page.
    void clearingTheOutlineEmptiesItAndSaysWhatToDo();
    void theOutlineSpeaksInTheDocumentsOwnWord();
    void leavingAPageForSomethingElseEmptiesTheOutline();

private:
    QSqlDatabase& database()
    {
        m_database = QSqlDatabase::database(m_connectionName);
        return m_database;
    }

    // Writes a page with three headings and a paragraph under each.
    static void writeAPageInto(DocumentRichEdit* editor);

    QSqlDatabase  m_database;
    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentOutline::init()
{
    m_connectionName = QStringLiteral("outline_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
    QVERIFY(m_settingsFolder.isValid());

    // Never the real settings file (CLAUDE.md §10.1).
    DocumentWidgetState::setSettingsFileOverride(
        m_settingsFolder.filePath(QStringLiteral("state.ini")));
}

void TestDocumentOutline::cleanup()
{
    DocumentWidgetState::setSettingsFileOverride(QString());
    closeDatabase(m_connectionName);
}

void TestDocumentOutline::writeAPageInto(DocumentRichEdit* editor)
{
    const struct {
        DocumentParagraphStyles::Style style;
        const char*                    words;
    } lines[] = {
        {DocumentParagraphStyles::Style::Heading1, "Responsibilities"},
        {DocumentParagraphStyles::Style::Normal, "The master is responsible."},
        {DocumentParagraphStyles::Style::Heading1, "Preparation"},
        {DocumentParagraphStyles::Style::Normal, "Rig the lines."},
        {DocumentParagraphStyles::Style::Heading2, "Snap-back zones"},
        {DocumentParagraphStyles::Style::Normal, "Mark them in red."},
    };

    QTextCursor writing = editor->textCursor();
    bool        first   = true;
    for (const auto& line : lines) {
        if (!first) {
            writing.insertBlock();
        }
        first = false;
        editor->setTextCursor(writing);
        DocumentParagraphStyles::apply(editor, line.style);
        editor->insertPlainText(QString::fromLatin1(line.words));
        writing = editor->textCursor();
    }
}

void TestDocumentOutline::theOutlineListsThePagesHeadings()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    writeAPageInto(&editor);

    DocumentPageOutline outline;
    outline.follow(&editor, QStringLiteral("2"), SpaceKind::Manual);

    QCOMPARE(outline.entries().size(), 3);
    QVERIFY2(outline.entries().at(0).contains(QStringLiteral("Responsibilities")),
             qPrintable(outline.entries().join(QStringLiteral(" | "))));
    QVERIFY(outline.entries().at(2).contains(QStringLiteral("Snap-back zones")));

    // Only headings: the paragraphs under them are not places to jump to.
    QVERIFY(outline.entries().filter(QStringLiteral("Rig the lines")).isEmpty());
}

void TestDocumentOutline::theHeadingsAreNumberedFromThePageNumber()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    writeAPageInto(&editor);

    DocumentPageOutline outline;
    outline.follow(&editor, QStringLiteral("2.1"), SpaceKind::Manual);

    // §4: "in 2.1, a Heading 1 is 2.1.1". The same numbers the tree and the
    // printed output use, so one number means one place in the manual.
    QVERIFY2(outline.entries().at(0).startsWith(QStringLiteral("2.1.1")),
             qPrintable(outline.entries().at(0)));
    QVERIFY2(outline.entries().at(1).startsWith(QStringLiteral("2.1.2")),
             qPrintable(outline.entries().at(1)));
    QVERIFY2(outline.entries().at(2).startsWith(QStringLiteral("2.1.2.1")),
             qPrintable(outline.entries().at(2)));
}

void TestDocumentOutline::aCollectionPageNumbersItsHeadingsWithinThePage()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    writeAPageInto(&editor);

    // §4: "Collections are not numbered", so a Collection page passes no
    // number of its own. Its headings are still numbered **within the
    // page** — 1, 2, 2.1 — because a circular with half a dozen headings
    // is as much easier to refer to as a manual section is. What a
    // Collection has no part of is the document-wide numbering of pages.
    DocumentPageOutline outline;
    outline.follow(&editor, QString(), SpaceKind::Collection);

    QCOMPARE(outline.entries().at(0), QStringLiteral("1 Responsibilities"));
    QCOMPARE(outline.entries().at(2), QStringLiteral("2.1 Snap-back zones"));
}

void TestDocumentOutline::aPageWithNoHeadingsSaysSoRatherThanShowingAnEmptyBox()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    editor.setPlainText(QStringLiteral("One paragraph and nothing else."));

    DocumentPageOutline outline;
    outline.follow(&editor, QStringLiteral("1"), SpaceKind::Manual);

    QVERIFY(outline.entries().isEmpty());
    // A page with no headings is ordinary; an empty box looks like a fault.
    QVERIFY(outline.findChild<QListWidget*>(QStringLiteral("outlineList")) != nullptr);
    QVERIFY(!outline.findChild<QListWidget*>(QStringLiteral("outlineList"))
                 ->isVisibleTo(&outline));
}

void TestDocumentOutline::theOutlineFollowsTheCursor()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    writeAPageInto(&editor);

    DocumentPageOutline outline;
    outline.follow(&editor, QStringLiteral("2"), SpaceKind::Manual);

    // §7: "it follows the cursor while editing" — the heading the cursor is
    // in or under, which is the last one at or before it.
    QTextCursor atTheTop = editor.textCursor();
    atTheTop.movePosition(QTextCursor::Start);
    editor.setTextCursor(atTheTop);
    QCOMPARE(outline.currentEntry(), 0);

    QTextCursor atTheEnd = editor.textCursor();
    atTheEnd.movePosition(QTextCursor::End);
    editor.setTextCursor(atTheEnd);
    QCOMPARE(outline.currentEntry(), 2);
}

void TestDocumentOutline::clickingAnEntryMovesTheCursorToThatHeading()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    writeAPageInto(&editor);

    DocumentPageOutline outline;
    outline.follow(&editor, QStringLiteral("2"), SpaceKind::Manual);

    auto* list = outline.findChild<QListWidget*>(QStringLiteral("outlineList"));
    QVERIFY(list != nullptr);
    QCOMPARE(list->count(), 3);

    // §7: "clicking one scrolls to it". Emitted rather than clicked, because
    // a window that has never been shown has no row to click at.
    emit list->itemClicked(list->item(2));

    const QTextCursor landed = editor.textCursor();
    QCOMPARE(landed.block().text(), QStringLiteral("Snap-back zones"));
}

void TestDocumentOutline::theOutlineChangesWithTheText()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    writeAPageInto(&editor);

    DocumentPageOutline outline;
    outline.follow(&editor, QStringLiteral("2"), SpaceKind::Manual);
    QCOMPARE(outline.entries().size(), 3);

    // A fourth heading typed while the outline is on screen. Nothing is
    // stored, so there is nothing to refresh by hand: the outline reads the
    // open document whenever it changes (CLAUDE.md §6.7).
    QTextCursor writing = editor.textCursor();
    writing.movePosition(QTextCursor::End);
    writing.insertBlock();
    editor.setTextCursor(writing);
    DocumentParagraphStyles::apply(&editor, DocumentParagraphStyles::Style::Heading1);
    editor.insertPlainText(QStringLiteral("Letting go"));

    QCOMPARE(outline.entries().size(), 4);
    QVERIFY2(outline.entries().last().contains(QStringLiteral("Letting go")),
             qPrintable(outline.entries().join(QStringLiteral(" | "))));
}


// **The outline's own messages must use the document's word too**
// (documents-editor-fixes-spec.md §3.2). Seen on screen: in a Collection,
// with a page open that had no headings, the panel said "This **section**
// has no headings yet".
//
// The panel's title, "On this page", is its own name and stays as it is —
// that is the one allowed use of the word, recorded in tst_DocumentWording.
// These two sentences are about the reader's document and must follow it.
//
// Where there is no document to speak of — the register, a File document,
// an empty library — neither word is right, so neither is used.
void TestDocumentOutline::theOutlineSpeaksInTheDocumentsOwnWord()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    editor.setHtml(QStringLiteral("<p>Words, and not one heading.</p>"));

    DocumentPageOutline outline;

    outline.follow(&editor, QStringLiteral("2"), SpaceKind::Manual);
    QCOMPARE(outline.message(), QStringLiteral("This section has no headings yet"));

    outline.follow(&editor, QString(), SpaceKind::Collection);
    QCOMPARE(outline.message(), QStringLiteral("This page has no headings yet"));

    // Nothing open, but the reader is looking at a manual: the invitation
    // names what to pick.
    outline.follow(nullptr, QString(), SpaceKind::Manual);
    QCOMPARE(outline.message(), QStringLiteral("Select a section to see its headings"));

    outline.follow(nullptr, QString(), SpaceKind::Collection);
    QCOMPARE(outline.message(), QStringLiteral("Select a page to see its headings"));

    // The register, a File document, an empty library: no document, so no
    // word for its children either.
    outline.follow(nullptr, QString(), SpaceKind::Unset);
    QCOMPARE(outline.message(), QStringLiteral("Open a document to see its headings"));
}

void TestDocumentOutline::clearingTheOutlineEmptiesItAndSaysWhatToDo()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    writeAPageInto(&editor);

    DocumentPageOutline outline;
    outline.follow(&editor, QStringLiteral("2"), SpaceKind::Manual);
    QCOMPARE(outline.entries().size(), 3);

    outline.clear();

    QVERIFY2(outline.entries().isEmpty(), "the headings of a page nobody is on");
    QCOMPARE(outline.message(), QStringLiteral("Select a section to see its headings"));
}

void TestDocumentOutline::leavingAPageForSomethingElseEmptiesTheOutline()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentDetailView detail(images);

    // Every way the middle column can stop showing a page. Each must say so,
    // or the right-hand column goes on describing a page that is no longer
    // there — which is what "On this page (1) 1.1 Responsibilities" over a
    // document's overview was.
    int        announced = 0;
    QObject::connect(&detail, &DocumentDetailView::outlineSourceChanged, &detail,
                     [&announced](DocumentRichEdit* editor, const QString&) {
                         if (editor == nullptr) {
                             ++announced;
                         }
                     });

    detail.showFolder({QStringLiteral("Company")}, {}, /*editable=*/true);
    QCOMPARE(announced, 1);

    detail.showDocument({QStringLiteral("Company")}, DocumentSpace(), QString(), QString(),
                        ReviewUrgency::None, {}, /*editable=*/true);
    QCOMPARE(announced, 2);

    detail.showEmptyLibrary(/*editable=*/true);
    QCOMPARE(announced, 3);

    detail.showNothing(QStringLiteral("Nothing is selected"));
    QCOMPARE(announced, 4);

    detail.showRegister();
    QCOMPARE(announced, 5);

    detail.showFile(DocumentSpace(), DocumentFileState(), QString(), {}, /*editable=*/true);
    QCOMPARE(announced, 6);
}

void TestDocumentOutline::theSectionFoldsAndTheFoldIsRemembered()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    writeAPageInto(&editor);

    {
        DocumentPageOutline outline;
        outline.follow(&editor, QStringLiteral("2"), SpaceKind::Manual);
        QVERIFY2(!outline.isFolded(), "open to begin with, like the attachments section");

        auto* fold = outline.findChild<QToolButton*>(QStringLiteral("outlineFoldButton"));
        QVERIFY(fold != nullptr);
        fold->click();
        QVERIFY(outline.isFolded());
    }

    // The same rule the rest of the screen follows: a fold the reader chose
    // lasts across runs (document-library-spec.md §5).
    DocumentPageOutline again;
    QVERIFY2(again.isFolded(), "a fold the reader chose outlives the panel");
}

QTEST_MAIN(TestDocumentOutline)
#include "tst_DocumentOutline.moc"
