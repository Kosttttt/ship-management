#include "DocumentAttachmentTestSupport.h"

#include "modules/documents/domain/DocumentNumbering.h"
#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/data/DocumentImageStore.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentParagraphStyles.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QLabel>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QFontMetrics>
#include <QTextBlock>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **Numbers that are computed, never typed or stored**
// (documents-editor-redesign-spec.md §4).
//
// The rule is `CLAUDE.md` §6.7 applied to section numbers: a stored number
// goes stale the moment a section moves. The follow-ups round wrote
// "1 General" into a new manual's first section, which this round replaces —
// so the suite also checks that nothing stored carries a number.
class TestDocumentNumbering : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §4: "1, 2, 3; a subsection of 2 is 2.1, 2.2."
    void sectionsAreNumberedByTheirPosition();
    void subsectionsContinueFromTheirParent();
    void threeLevelsDeepKeepsGoing();

    // §4: "Moving or inserting a section renumbers everything after it."
    void insertingASectionRenumbersTheRest();

    // §4: "Collections are not numbered."
    void collectionsAreNotNumbered();
    void fileDocumentsHaveNoNumbers();

    // §4: headings continue from the page's number.
    void headingsContinueFromThePageNumber();
    void goingBackUpALevelRestartsTheDeeperOnes();
    void aSkippedLevelDoesNotProduceAZero();

    // §4: "The stored content and the stored title contain no number."
    void nothingIsStoredWithANumberInIt();
    void aNewManualsFirstSectionIsCalledGeneral();

    // §4: shown in the page header, in front of the title box.
    void theHeaderDrawsTheNumberBesideTheTitle();

    // documents-editor-fixes-spec.md §3.1: and beside the headings in the
    // text itself, not only in the outline.
    void theHeadingsAreNumberedBesideTheTextTheyName();
    void aCollectionPagesHeadingsAreNotNumbered();
    void theDrawnNumbersAreInNoneOfTheStoredText();
    void theNumbersFollowTheHeadingsAsTheyAreEdited();
    void theStripIsWideEnoughForTheNumbersAsTheyAreDrawn();

    // §4: "Existing titles that already begin with a typed number are left
    // alone."
    void aTypedNumberInAnOldTitleIsLeftAlone();

private:
    // A member, not a temporary: DocumentImageStore takes a reference, and a
    // QSqlDatabase returned by value would be dead before it used it.
    QSqlDatabase& database()
    {
        m_openDatabase = QSqlDatabase::database(m_connectionName);
        return m_openDatabase;
    }

    // A page with just the fields numbering looks at.
    static DocumentPage pageOf(const QString& id, const QString& parentId, int position);

    QSqlDatabase  m_openDatabase;
    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentNumbering::init()
{
    m_connectionName = QStringLiteral("numbering_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
    QVERIFY(m_settingsFolder.isValid());
}

void TestDocumentNumbering::cleanup()
{
    closeDatabase(m_connectionName);
}

DocumentPage TestDocumentNumbering::pageOf(const QString& id, const QString& parentId,
                                           int position)
{
    DocumentPage page;
    page.id       = id;
    page.parentId = parentId;
    page.position = position;
    return page;
}

void TestDocumentNumbering::sectionsAreNumberedByTheirPosition()
{
    const QList<DocumentPage> pages = {pageOf(QStringLiteral("a"), QString(), 0),
                                       pageOf(QStringLiteral("b"), QString(), 1),
                                       pageOf(QStringLiteral("c"), QString(), 2)};

    const QHash<QString, QString> numbers =
        DocumentNumbering::forPages(pages, SpaceKind::Manual);

    QCOMPARE(numbers.value(QStringLiteral("a")), QStringLiteral("1"));
    QCOMPARE(numbers.value(QStringLiteral("b")), QStringLiteral("2"));
    QCOMPARE(numbers.value(QStringLiteral("c")), QStringLiteral("3"));
}

void TestDocumentNumbering::subsectionsContinueFromTheirParent()
{
    // 1, 2, 2.1, 2.2, 3 — the mockup's own shape.
    const QList<DocumentPage> pages = {
        pageOf(QStringLiteral("one"), QString(), 0),
        pageOf(QStringLiteral("two"), QString(), 1),
        pageOf(QStringLiteral("two-a"), QStringLiteral("two"), 0),
        pageOf(QStringLiteral("two-b"), QStringLiteral("two"), 1),
        pageOf(QStringLiteral("three"), QString(), 2)};

    const QHash<QString, QString> numbers =
        DocumentNumbering::forPages(pages, SpaceKind::Manual);

    QCOMPARE(numbers.value(QStringLiteral("one")), QStringLiteral("1"));
    QCOMPARE(numbers.value(QStringLiteral("two")), QStringLiteral("2"));
    QCOMPARE(numbers.value(QStringLiteral("two-a")), QStringLiteral("2.1"));
    QCOMPARE(numbers.value(QStringLiteral("two-b")), QStringLiteral("2.2"));
    QCOMPARE(numbers.value(QStringLiteral("three")), QStringLiteral("3"));
}

void TestDocumentNumbering::threeLevelsDeepKeepsGoing()
{
    const QList<DocumentPage> pages = {
        pageOf(QStringLiteral("one"), QString(), 0),
        pageOf(QStringLiteral("one-one"), QStringLiteral("one"), 0),
        pageOf(QStringLiteral("one-one-one"), QStringLiteral("one-one"), 0),
        pageOf(QStringLiteral("one-one-two"), QStringLiteral("one-one"), 1)};

    const QHash<QString, QString> numbers =
        DocumentNumbering::forPages(pages, SpaceKind::Manual);

    QCOMPARE(numbers.value(QStringLiteral("one-one-one")), QStringLiteral("1.1.1"));
    QCOMPARE(numbers.value(QStringLiteral("one-one-two")), QStringLiteral("1.1.2"));
}

void TestDocumentNumbering::insertingASectionRenumbersTheRest()
{
    // What was 2 becomes 3 when something is put in front of it. Nothing is
    // rewritten anywhere for this to happen, which is the point of §4.
    QList<DocumentPage> pages = {pageOf(QStringLiteral("a"), QString(), 0),
                                 pageOf(QStringLiteral("b"), QString(), 1)};
    QCOMPARE(DocumentNumbering::forPages(pages, SpaceKind::Manual).value(QStringLiteral("b")),
             QStringLiteral("2"));

    pages.insert(1, pageOf(QStringLiteral("new"), QString(), 1));
    const QHash<QString, QString> after =
        DocumentNumbering::forPages(pages, SpaceKind::Manual);
    QCOMPARE(after.value(QStringLiteral("a")), QStringLiteral("1"));
    QCOMPARE(after.value(QStringLiteral("new")), QStringLiteral("2"));
    QCOMPARE(after.value(QStringLiteral("b")), QStringLiteral("3"));
}

void TestDocumentNumbering::collectionsAreNotNumbered()
{
    const QList<DocumentPage> pages = {pageOf(QStringLiteral("a"), QString(), 0),
                                       pageOf(QStringLiteral("b"), QString(), 1)};

    const QHash<QString, QString> numbers =
        DocumentNumbering::forPages(pages, SpaceKind::Collection);

    QVERIFY(numbers.isEmpty());
    QCOMPARE(DocumentNumbering::forPage(pages, SpaceKind::Collection, QStringLiteral("a")),
             QString());
}

void TestDocumentNumbering::fileDocumentsHaveNoNumbers()
{
    QVERIFY(DocumentNumbering::forPages({}, SpaceKind::File).isEmpty());
}

void TestDocumentNumbering::headingsContinueFromThePageNumber()
{
    // §4: "in section 2.1, Heading 1 → 2.1.1, Heading 2 → 2.1.1.1."
    const QStringList numbers =
        DocumentNumbering::forHeadings(QStringLiteral("2.1"), {1, 2});

    QCOMPARE(numbers.size(), 2);
    QCOMPARE(numbers.at(0), QStringLiteral("2.1.1"));
    QCOMPARE(numbers.at(1), QStringLiteral("2.1.1.1"));
}

void TestDocumentNumbering::goingBackUpALevelRestartsTheDeeperOnes()
{
    // H1, H2, H2, H1, H2 in section 3.
    const QStringList numbers =
        DocumentNumbering::forHeadings(QStringLiteral("3"), {1, 2, 2, 1, 2});

    QCOMPARE(numbers,
             QStringList({QStringLiteral("3.1"), QStringLiteral("3.1.1"),
                          QStringLiteral("3.1.2"), QStringLiteral("3.2"),
                          QStringLiteral("3.2.1")}));
}

void TestDocumentNumbering::aSkippedLevelDoesNotProduceAZero()
{
    // A Heading 3 with no Heading 2 above it. "3.1.0.1" is not a number
    // anybody would accept in a manual.
    const QStringList numbers =
        DocumentNumbering::forHeadings(QStringLiteral("3"), {1, 3});

    QCOMPARE(numbers.at(1), QStringLiteral("3.1.1.1"));
    for (const QString& number : numbers) {
        QVERIFY2(!number.contains(QStringLiteral(".0")), qPrintable(number));
    }
}

void TestDocumentNumbering::nothingIsStoredWithANumberInIt()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manualId));

    QString first;
    QString second;
    QVERIFY(s.pages.create(manualId, QString(), QStringLiteral("General"), &first));
    QVERIFY(s.pages.create(manualId, QString(), QStringLiteral("Mooring"), &second));

    // The stored titles are the words only — the "2" in front of "Mooring" on
    // screen exists nowhere in the database.
    std::optional<DocumentPage> stored;
    QVERIFY(s.pages.findById(second, &stored));
    QVERIFY(stored.has_value());
    QCOMPARE(stored->draftTitle, QStringLiteral("Mooring"));

    QList<DocumentPage> pages;
    QVERIFY(s.pages.listTree(manualId, &pages));
    QCOMPARE(DocumentNumbering::forPage(pages, SpaceKind::Manual, second),
             QStringLiteral("2"));
}

void TestDocumentNumbering::aNewManualsFirstSectionIsCalledGeneral()
{
    // §4: "New Manuals' first section is therefore titled General (shown as
    // '1 General'), not '1 General' as the follow-ups round wrote."
    QCOMPARE(DocumentWords::firstChildTitle(SpaceKind::Manual), QStringLiteral("General"));

    Stack   s(database(), officeContext());
    QString manualId;
    QString pageId;
    QVERIFY(s.creation.create(QString(), QString(), QStringLiteral("Deck Manual"),
                              SpaceKind::Manual, QString(), &manualId, &pageId));

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    QVERIFY(page.has_value());
    QCOMPARE(page->draftTitle, QStringLiteral("General"));

    // And it shows as "1 General".
    QList<DocumentPage> pages;
    QVERIFY(s.pages.listTree(manualId, &pages));
    QCOMPARE(DocumentNumbering::titleWithNumber(
                 DocumentNumbering::forPage(pages, SpaceKind::Manual, pageId),
                 page->draftTitle),
             QStringLiteral("1 General"));
}

// documents-editor-fixes-spec.md §3.1: "in section 1, a Heading 1 reads
// '1.1 Purpose' in the editor, Preview and reading view".
void TestDocumentNumbering::theHeadingsAreNumberedBesideTheTextTheyName()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    editor.setHtml(QStringLiteral("<h1>Purpose</h1><p>Words.</p>"
                                  "<h2>Who does it</h2><h1>Scope</h1>"));
    editor.setPageNumber(QStringLiteral("1"));

    QCOMPARE(editor.headingNumbers(),
             QStringList({QStringLiteral("1.1"), QStringLiteral("1.1.1"),
                          QStringLiteral("1.2")}));
}

void TestDocumentNumbering::aCollectionPagesHeadingsAreNotNumbered()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    editor.setHtml(QStringLiteral("<h1>Bunkering</h1><h1>Sounding</h1>"));

    // §4: "Collections are not numbered", so their pages pass no number and
    // nothing is drawn — not "1", not an empty strip taking up room.
    editor.setPageNumber(QString());
    QVERIFY(editor.headingNumbers().isEmpty());
}

void TestDocumentNumbering::theDrawnNumbersAreInNoneOfTheStoredText()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    editor.setHtml(QStringLiteral("<h1>Purpose</h1><h2>Who does it</h2>"));
    editor.setPageNumber(QStringLiteral("2.1"));

    QCOMPARE(editor.headingNumbers().first(), QStringLiteral("2.1.1"));

    // §4's rule, which §3.1 must not break: "The stored content and the
    // stored title contain no number." The numbers are painted beside the
    // text, so they are in neither the words nor the HTML that is saved —
    // and a section that moves is simply renumbered on the next repaint.
    QVERIFY2(!editor.toPlainText().contains(QStringLiteral("2.1.1")),
             qPrintable(editor.toPlainText()));
    QVERIFY2(!editor.toHtml().contains(QStringLiteral("2.1.1")),
             "nothing of the number reaches the database");
}

void TestDocumentNumbering::theNumbersFollowTheHeadingsAsTheyAreEdited()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    editor.setHtml(QStringLiteral("<h1>Purpose</h1><h1>Scope</h1>"));
    editor.setPageNumber(QStringLiteral("1"));
    QCOMPARE(editor.headingNumbers().size(), 2);

    // A third heading at the end: the numbers are read again, not kept.
    QTextCursor end = editor.textCursor();
    end.movePosition(QTextCursor::End);
    end.insertBlock();
    editor.setTextCursor(end);
    DocumentParagraphStyles::apply(&editor, DocumentParagraphStyles::Style::Heading1);
    editor.insertPlainText(QStringLiteral("Responsibilities"));

    QCOMPARE(editor.headingNumbers(),
             QStringList({QStringLiteral("1.1"), QStringLiteral("1.2"),
                          QStringLiteral("1.3")}));
}

// **The number must fit the room reserved for it** — the defect the
// developer saw on screen: a heading just given Heading 1 read ".2", with
// the leading digit cut off at the left edge, while a heading already on the
// page read "1.1".
//
// The cause is one font. widthNeeded() measured every number in the
// editor's own body font, and paintEvent drew each one in **the heading's
// font**, which is half as large again. The strip was therefore reserved
// narrower than the text it had to hold, and the painter — drawing
// right-aligned, as it must for "1.10" to line up under "1.9" — threw away
// the left of it.
//
// Asserted the way the painter works rather than against a pixel count, so
// this holds whatever the house heading sizes become.
void TestDocumentNumbering::theStripIsWideEnoughForTheNumbersAsTheyAreDrawn()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    editor.setHtml(QStringLiteral("<h1>Scope and application</h1>"
                                  "<h1>Who this applies to</h1>"));
    editor.setPageNumber(QStringLiteral("1"));

    const QStringList drawn = editor.headingNumbers();
    QCOMPARE(drawn.size(), 2);

    // Every number, measured in the font its own heading is drawn in.
    int widest = 0;
    int index  = 0;
    for (QTextBlock block = editor.document()->begin(); block.isValid();
         block = block.next()) {
        const int level = block.blockFormat().headingLevel();
        if (level < 1 || level > 3) {
            continue;
        }
        QFont font = block.charFormat().font();
        if (block.charFormat().fontPointSize() > 0) {
            font.setPointSizeF(block.charFormat().fontPointSize());
        }
        widest = qMax(widest, QFontMetrics(font).horizontalAdvance(drawn.at(index)));
        ++index;
    }
    QCOMPARE(index, drawn.size());

    // A heading's font is bigger than the body's, which is the whole point
    // of the bug: if this ever stops being true the test below proves
    // nothing and should be reconsidered rather than deleted.
    QVERIFY2(widest > QFontMetrics(editor.font()).horizontalAdvance(drawn.first()),
             "a heading is drawn larger than body text");

    QVERIFY2(editor.headingNumbersWidth() >= widest,
             qPrintable(QStringLiteral("reserved %1 px for numbers that need %2 px")
                            .arg(editor.headingNumbersWidth())
                            .arg(widest)));
}

void TestDocumentNumbering::theHeaderDrawsTheNumberBesideTheTitle()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString pageId;
    QVERIFY(s.creation.create(QString(), QString(), QStringLiteral("Deck Manual"),
                              SpaceKind::Manual, QString(), &manualId, &pageId));

    std::optional<DocumentSpace> space;
    QVERIFY(s.spaces.findById(manualId, &space));
    QVERIFY(space.has_value());
    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    QVERIFY(page.has_value());

    DocumentPageStatus status(s.revisions, s.attachments, s.snapshotRows);
    DocumentPageState  state;
    QVERIFY(status.stateFor(*page, /*spaceIsManual=*/true, &state));

    DocumentPageView view(s.images);
    view.showPage(state, *space, QString(), {}, /*editable=*/true, QStringLiteral("1"));

    // The number is its own label, and the title box holds only the words —
    // so typing over the title cannot eat the number.
    auto* number = view.findChild<QLabel*>(QStringLiteral("pageNumberLabel"));
    auto* title  = view.findChild<QLineEdit*>(QStringLiteral("pageTitleEdit"));
    QVERIFY(number != nullptr);
    QVERIFY(title != nullptr);
    QCOMPARE(number->text(), QStringLiteral("1"));
    QCOMPARE(title->text(), QStringLiteral("General"));
}

void TestDocumentNumbering::aTypedNumberInAnOldTitleIsLeftAlone()
{
    // §4: "Existing titles that already begin with a typed number (test data)
    // are left alone; the developer will tidy them. Do not strip them
    // automatically." So an old "1 General" shows as "1 1 General" — which
    // looks wrong on purpose, and is how the developer finds the ones to tidy.
    Stack   s(database(), officeContext());
    QString manualId;
    QVERIFY(addDocument(s, QStringLiteral("Old Manual"), SpaceKind::Manual, &manualId));

    QString pageId;
    QVERIFY(s.pages.create(manualId, QString(), QStringLiteral("1 General"), &pageId));

    std::optional<DocumentPage> stored;
    QVERIFY(s.pages.findById(pageId, &stored));
    QVERIFY(stored.has_value());
    QCOMPARE(stored->draftTitle, QStringLiteral("1 General"));

    QList<DocumentPage> pages;
    QVERIFY(s.pages.listTree(manualId, &pages));
    QCOMPARE(DocumentNumbering::titleWithNumber(
                 DocumentNumbering::forPage(pages, SpaceKind::Manual, pageId),
                 stored->draftTitle),
             QStringLiteral("1 1 General"));
}

QTEST_MAIN(TestDocumentNumbering)
#include "tst_DocumentNumbering.moc"
