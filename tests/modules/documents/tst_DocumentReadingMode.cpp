#include "DocumentAttachmentTestSupport.h"

#include "modules/documents/ui/DocumentEditorToolbar.h"
#include "modules/documents/ui/DocumentPageEditor.h"
#include "modules/documents/ui/DocumentPageHeader.h"
#include "modules/documents/ui/DocumentPageToolbar.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QToolButton>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **Reading mode** (documents-polish-before-import-spec.md §3).
//
// The screen-level half of it — which widgets go and which stay — is pressed
// here on the page view, which owns the toolbars and the text. The tree and
// the side panels are hidden by DocumentReadingMode and are a matter of two
// setVisible calls; what is worth a test is that the header line stays, that
// the text really is set wider and larger, and that a page opened while
// reading mode is on opens in it rather than bringing the toolbar back.
class TestDocumentReadingMode : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theToolbarsGoAndTheHeaderStays();
    void theTextIsCentredAndLarger();
    void aPageOpenedInReadingModeStaysInIt();
    void theTableBarStaysAwayInReadingMode();
    void leavingPutsEverythingBack();
    void theButtonAsksTheScreenRatherThanDecidingItself();

private:
    QSqlDatabase& database()
    {
        m_database = QSqlDatabase::database(m_connectionName);
        return m_database;
    }

    // One manual with two sections, opened in the view.
    struct Fixture {
        DocumentSpace     document;
        DocumentPageState first;
        DocumentPageState second;
    };
    bool build(Stack& s, Fixture* fixture);

    static void show(DocumentPageView& view, const Fixture& fixture, bool secondPage);

    QSqlDatabase  m_database;
    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentReadingMode::init()
{
    m_connectionName = QStringLiteral("reading_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
    QVERIFY(m_settingsFolder.isValid());
}

void TestDocumentReadingMode::cleanup()
{
    closeDatabase(m_connectionName);
}

bool TestDocumentReadingMode::build(Stack& s, Fixture* fixture)
{
    QString manual;
    if (!addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual)) {
        return false;
    }
    QString first;
    QString second;
    if (!s.pages.create(manual, QString(), QStringLiteral("General"), &first)
        || !s.pages.create(manual, QString(), QStringLiteral("Mooring"), &second)) {
        return false;
    }
    if (!s.pages.saveDraft(first, QStringLiteral("General"),
                           QStringLiteral("<h1>Purpose</h1><p>Words.</p>"))
        || !s.pages.saveDraft(second, QStringLiteral("Mooring"),
                              QStringLiteral("<h1>Lines</h1><p>More words.</p>"))) {
        return false;
    }

    std::optional<DocumentSpace> space;
    if (!s.spaces.findById(manual, &space) || !space.has_value()) {
        return false;
    }
    fixture->document = *space;

    for (const auto& pair : {std::make_pair(first, &fixture->first),
                             std::make_pair(second, &fixture->second)}) {
        std::optional<DocumentPage> page;
        if (!s.pages.findById(pair.first, &page) || !page.has_value()
            || !s.status.stateFor(*page, /*spaceIsManual=*/true, pair.second)) {
            return false;
        }
    }
    return true;
}

void TestDocumentReadingMode::show(DocumentPageView& view, const Fixture& fixture,
                                   bool secondPage)
{
    const DocumentPageState& state = secondPage ? fixture.second : fixture.first;
    view.showPage(state, fixture.document, QStringLiteral("Rev 1 in force"),
                  {QStringLiteral("Deck Manual"),
                   secondPage ? QStringLiteral("Mooring") : QStringLiteral("General")},
                  /*editable=*/true, secondPage ? QStringLiteral("2") : QStringLiteral("1"));
}

// §3: "the toolbars are hidden … the header line (number, title, revision)
// stays".
void TestDocumentReadingMode::theToolbarsGoAndTheHeaderStays()
{
    Stack   s(database(), officeContext());
    Fixture fixture;
    QVERIFY(build(s, &fixture));

    DocumentPageView view(s.images);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    show(view, fixture, /*secondPage=*/false);

    auto* header = view.findChild<DocumentPageHeader*>();
    QVERIFY(header != nullptr);
    auto* pageToolbar = view.findChild<DocumentPageToolbar*>();
    QVERIFY(pageToolbar != nullptr);

    QVERIFY2(pageToolbar->isVisible(), "the page toolbar is there to begin with");

    view.setReadingMode(true);
    QVERIFY(view.isReadingMode());

    QVERIFY2(!pageToolbar->isVisible(), "the page toolbar goes in reading mode");
    QVERIFY2(header->isVisible(), "the header line stays — §3 says so explicitly");
    QVERIFY2(header->headerLine().contains(QStringLiteral("Rev 1")),
             qPrintable(header->headerLine()));

    // And the button shows which state the screen is in, so there is
    // something on screen to turn it off with.
    auto* button = view.findChild<QToolButton*>(QStringLiteral("readingModeButton"));
    QVERIFY(button != nullptr);
    QVERIFY(button->isChecked());
    QVERIFY2(button->isVisible(), "the way out must not be one of the things hidden");
}

// §3: "the page text is centred with a comfortable maximum line width (about
// 80 characters) and slightly larger type".
void TestDocumentReadingMode::theTextIsCentredAndLarger()
{
    Stack   s(database(), officeContext());
    Fixture fixture;
    QVERIFY(build(s, &fixture));

    DocumentPageView view(s.images);
    view.resize(1400, 800); // wide enough that 80 characters leaves a gutter
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    show(view, fixture, /*secondPage=*/false);

    auto* editor = view.findChild<DocumentRichEdit*>(QStringLiteral("documentEditor"));
    QVERIFY(editor != nullptr);

    const qreal before = editor->font().pointSizeF();

    view.setReadingMode(true);
    QVERIFY(editor->isReadingMode());

    QVERIFY2(editor->font().pointSizeF() > before,
             qPrintable(QStringLiteral("%1 should be larger than %2")
                            .arg(editor->font().pointSizeF())
                            .arg(before)));

    // Centred: the same gutter on both sides. On the left the heading-number
    // strip sits inside the gutter, beside the headings it numbers, so it is
    // the strip's width that has to come off — and the strip is wider now
    // than it was, because the font is larger.
    const QMargins margins = editor->textMargins();
    QVERIFY2(margins.right() > 0, "a gutter on the right");
    const int leftGutter = margins.left() - editor->headingNumbersWidth();
    QVERIFY2(leftGutter > 0, "and on the left");
    QVERIFY2(qAbs(leftGutter - margins.right()) <= 1,
             qPrintable(QStringLiteral("left %1, right %2 — not centred")
                            .arg(leftGutter)
                            .arg(margins.right())));

    // About 80 characters, not some arbitrary fraction.
    const int column = editor->width() - margins.left() - margins.right();
    const int wanted = QFontMetrics(editor->font()).averageCharWidth() * 80;
    QVERIFY2(qAbs(column - wanted) <= 4,
             qPrintable(QStringLiteral("column %1 px, 80 characters is %2 px")
                            .arg(column)
                            .arg(wanted)));
}

// A page opened while reading mode is on must open in it. showPage() rebuilds
// the toolbar from the page's own state, which knows nothing about reading
// mode — so without the re-apply the toolbar comes straight back.
void TestDocumentReadingMode::aPageOpenedInReadingModeStaysInIt()
{
    Stack   s(database(), officeContext());
    Fixture fixture;
    QVERIFY(build(s, &fixture));

    DocumentPageView view(s.images);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    show(view, fixture, /*secondPage=*/false);
    view.setReadingMode(true);

    auto* pageToolbar = view.findChild<DocumentPageToolbar*>();
    QVERIFY(pageToolbar != nullptr);
    QVERIFY(!pageToolbar->isVisible());

    // The next section — what Ctrl+PageDown does.
    show(view, fixture, /*secondPage=*/true);

    QVERIFY2(!pageToolbar->isVisible(),
             "opening the next section must not bring the toolbar back");
    auto* editor = view.findChild<DocumentRichEdit*>(QStringLiteral("documentEditor"));
    QVERIFY(editor != nullptr);
    QVERIFY2(editor->isReadingMode(), "and the text stays wide");
}

// §3 asks the report to say whether the contextual table bar returns inside
// reading mode. It does not, and this is what holds it to that: the bar
// follows the cursor, so hiding it once would not have been enough.
void TestDocumentReadingMode::theTableBarStaysAwayInReadingMode()
{
    Stack   s(database(), officeContext());
    Fixture fixture;
    QVERIFY(build(s, &fixture));

    DocumentPageView view(s.images);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    show(view, fixture, /*secondPage=*/false);

    auto* editorPage = view.findChild<DocumentPageEditor*>();
    QVERIFY(editorPage != nullptr);
    auto* editor = view.findChild<DocumentRichEdit*>(QStringLiteral("documentEditor"));
    QVERIFY(editor != nullptr);

    // A table, and the cursor in it.
    QTextCursor cursor = editor->textCursor();
    cursor.movePosition(QTextCursor::End);
    cursor.insertTable(2, 2);
    editor->setTextCursor(cursor);
    QVERIFY2(editorPage->toolbar()->tableBar()->isVisible(),
             "the table bar appears for a cursor in a table, as step 5 settled");

    view.setReadingMode(true);
    QVERIFY2(!editorPage->toolbar()->tableBar()->isVisible(),
             "and goes in reading mode");

    // Moving the cursor inside the table must not bring it back: followCursor
    // runs on every move.
    cursor.movePosition(QTextCursor::NextCharacter);
    editor->setTextCursor(cursor);
    QVERIFY2(!editorPage->toolbar()->tableBar()->isVisible(),
             "a cursor move inside the table must not bring it back");

    view.setReadingMode(false);
    QVERIFY2(editorPage->toolbar()->tableBar()->isVisible(),
             "and it comes back when the reader leaves");
}

// §3: "Leaving puts everything back exactly as it was."
void TestDocumentReadingMode::leavingPutsEverythingBack()
{
    Stack   s(database(), officeContext());
    Fixture fixture;
    QVERIFY(build(s, &fixture));

    DocumentPageView view(s.images);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    show(view, fixture, /*secondPage=*/false);

    auto* editor = view.findChild<DocumentRichEdit*>(QStringLiteral("documentEditor"));
    QVERIFY(editor != nullptr);
    auto* pageToolbar = view.findChild<DocumentPageToolbar*>();
    QVERIFY(pageToolbar != nullptr);

    const qreal    size    = editor->font().pointSizeF();
    const QMargins margins = editor->textMargins();

    // On and off three times: the text size is remembered, not stepped, so
    // going in and out must not grow it.
    for (int round = 0; round < 3; ++round) {
        view.setReadingMode(true);
        view.setReadingMode(false);
    }

    QVERIFY(!view.isReadingMode());
    QCOMPARE(editor->font().pointSizeF(), size);
    QCOMPARE(editor->textMargins(), margins);
    QVERIFY(pageToolbar->isVisible());
    QVERIFY(!editor->isReadingMode());
}

// The button does not hide the panels itself — it asks the screen, which owns
// the tree and the side panels. A view that hid its own furniture and left
// the tree there would be half a reading mode.
void TestDocumentReadingMode::theButtonAsksTheScreenRatherThanDecidingItself()
{
    Stack   s(database(), officeContext());
    Fixture fixture;
    QVERIFY(build(s, &fixture));

    DocumentPageView view(s.images);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    show(view, fixture, /*secondPage=*/false);

    auto* button = view.findChild<QToolButton*>(QStringLiteral("readingModeButton"));
    QVERIFY(button != nullptr);

    QSignalSpy asked(&view, &DocumentPageView::readingModeToggleRequested);
    button->click();

    QCOMPARE(asked.size(), 1);
    QVERIFY2(!view.isReadingMode(),
             "the view does not turn itself on — the screen does, once it has "
             "hidden the tree and the panels too");
}

QTEST_MAIN(TestDocumentReadingMode)
#include "tst_DocumentReadingMode.moc"
