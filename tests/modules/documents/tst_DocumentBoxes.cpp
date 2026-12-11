#include "DocumentAttachmentTestSupport.h"

#include "modules/documents/domain/DocumentBlocks.h"
#include "modules/documents/domain/DocumentDiff.h"
#include "modules/documents/ui/DocumentBoxes.h"
#include "modules/documents/ui/DocumentRichEdit.h"
#include "modules/documents/data/DocumentSearchQuery.h"
#include "modules/documents/ui/WordPasteCleaner.h"

#include <QMenu>
#include <QTextTable>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;
using namespace DocumentAttachmentTestSupport;

// **Warning, Caution and Note boxes** (documents-editor-redesign-spec.md §5).
//
// §5 does not only ask for the three boxes; it asks for the *representation*
// to be chosen so that a box survives everything that happens to a page, and
// for the choice to be proved: "Must survive save → reload, publish, history,
// Compare, Preview, search indexing, and Word paste. Choose the
// representation that does (the editor's HTML loses custom properties — prove
// the round trip with a test)."
//
// So this suite is the evidence for the choice recorded in DocumentBoxes.h. It
// starts with the measurement that ruled out the obvious first idea — a custom
// format property — and then takes a box through each of those passes in turn.
class TestDocumentBoxes : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // The measurement §5 asked for, as a test rather than a note: a custom
    // property is lost by the HTML round trip and a table's background is not.
    void aCustomFormatPropertyIsLostByTheHtmlRoundTrip();
    void aOneCellTableAndItsBackgroundSurviveTheHtmlRoundTrip();

    // §5's three kinds, and reading the kind back from what was stored.
    void theThreeKindsAreDistinguishable();
    void aBoxIsReadBackAsTheKindItWasInsertedAs();

    // §5: "The box's label ('Warning') is drawn, not typed."
    void theLabelIsWrittenByTheEditorAndNotByTheReader();

    // §5's round trips.
    void aBoxSurvivesSavingAndReopeningThePage();
    void aBoxSurvivesPublishing();
    void theWordsInABoxAreFoundBySearch();
    void compareSeesTheWordsInABox();
    void aBoxSurvivesTheWordPasteCleaner();

    // §5: "Change kind ... or remove the box from right-click (removing keeps
    // the text)."
    void changingTheKindKeepsTheText();
    void removingTheBoxKeepsTheText();
    void theRightClickItemsAppearOnlyInsideABox();

    // documents-editor-fixes-spec.md §3.3: the same kind of warning must not
    // look like two different things depending on how many words are in it.
    void aBoxSpansTheTextWidthHoweverShortTheText();

private:
    QSqlDatabase& database()
    {
        m_database = QSqlDatabase::database(m_connectionName);
        return m_database;
    }

    QSqlDatabase m_database;
    QString      m_connectionName;
    QTemporaryDir m_folder;
};

void TestDocumentBoxes::init()
{
    m_connectionName = QStringLiteral("boxes_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
    QVERIFY(m_folder.isValid());
}

void TestDocumentBoxes::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentBoxes::aCustomFormatPropertyIsLostByTheHtmlRoundTrip()
{
    // The first idea, measured: put the kind in the format itself.
    QTextDocument written;
    QTextCursor   cursor(&written);
    QTextTableFormat format;
    format.setProperty(QTextFormat::UserProperty + 1, QStringLiteral("Warning"));
    cursor.insertTable(1, 1, format);

    QTextDocument read;
    read.setHtml(written.toHtml());

    QTextCursor inside(&read);
    inside.movePosition(QTextCursor::Start);
    inside.movePosition(QTextCursor::NextCharacter);
    QTextTable* table = inside.currentTable();
    QVERIFY2(table != nullptr, "the table itself survives");
    QVERIFY2(!table->format().hasProperty(QTextFormat::UserProperty + 1),
             "a custom property does not — which is why the kind is not stored in one");
}

void TestDocumentBoxes::aOneCellTableAndItsBackgroundSurviveTheHtmlRoundTrip()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    DocumentBoxes::insert(&editor, DocumentBoxes::Kind::Warning);

    QTextDocument read;
    read.setHtml(editor.toHtml());

    QTextCursor inside(&read);
    inside.movePosition(QTextCursor::Start);
    inside.movePosition(QTextCursor::NextCharacter);
    QTextTable* table = inside.currentTable();
    QVERIFY(table != nullptr);
    QCOMPARE(table->rows(), 1);
    QCOMPARE(table->columns(), 1);

    // The fill is what carries the kind, so it is the one thing that must
    // come back byte for byte.
    QCOMPARE(table->format().background().color().name(),
             DocumentBoxes::fillColour(DocumentBoxes::Kind::Warning).name());
}

void TestDocumentBoxes::theThreeKindsAreDistinguishable()
{
    const DocumentBoxes::Kind kinds[] = {DocumentBoxes::Kind::Warning,
                                         DocumentBoxes::Kind::Caution,
                                         DocumentBoxes::Kind::Note};
    QStringList fills;
    QStringList labels;
    for (const DocumentBoxes::Kind kind : kinds) {
        fills.append(DocumentBoxes::fillColour(kind).name());
        labels.append(DocumentBoxes::label(kind));
    }

    // Distinct fills, because the fill is how the kind is read back: two the
    // same would make a Caution open as a Warning.
    QCOMPARE(QSet<QString>(fills.begin(), fills.end()).size(), 3);
    QCOMPARE(QSet<QString>(labels.begin(), labels.end()).size(), 3);
    QVERIFY(labels.contains(QStringLiteral("Warning")));
    QVERIFY(labels.contains(QStringLiteral("Caution")));
    QVERIFY(labels.contains(QStringLiteral("Note")));
}

void TestDocumentBoxes::aBoxIsReadBackAsTheKindItWasInsertedAs()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));

    const DocumentBoxes::Kind kinds[] = {DocumentBoxes::Kind::Warning,
                                         DocumentBoxes::Kind::Caution,
                                         DocumentBoxes::Kind::Note};
    for (const DocumentBoxes::Kind kind : kinds) {
        DocumentRichEdit editor(images);
        DocumentBoxes::insert(&editor, kind);
        editor.insertPlainText(QStringLiteral("never stand in the snap-back zone"));

        DocumentRichEdit reopened(images);
        reopened.setHtml(editor.toHtml());

        QTextCursor inside = reopened.textCursor();
        inside.movePosition(QTextCursor::Start);
        inside.movePosition(QTextCursor::NextCharacter);

        DocumentBoxes::Kind readBack = DocumentBoxes::Kind::Note;
        QVERIFY2(DocumentBoxes::boxAt(inside, &readBack) != nullptr,
                 qPrintable(DocumentBoxes::label(kind)));
        QCOMPARE(int(readBack), int(kind));
    }
}

void TestDocumentBoxes::theLabelIsWrittenByTheEditorAndNotByTheReader()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    DocumentBoxes::insert(&editor, DocumentBoxes::Kind::Warning);
    editor.insertPlainText(QStringLiteral("mind the wire"));

    // §5: "drawn, not typed" — the editor writes the word, so a box cannot
    // be left without its label and a Warning cannot be labelled Note. It
    // is in the cell's text, which is the only place a QTextDocument has to
    // put it, and it is therefore published and indexed with the warning it
    // belongs to — which is the right answer for a search for "warning".
    QVERIFY2(editor.toPlainText().contains(QStringLiteral("Warning:")),
             qPrintable(editor.toPlainText()));
    QVERIFY(editor.toPlainText().contains(QStringLiteral("mind the wire")));

    // And the **kind** does not come from that word: typing over it leaves
    // the box a Warning, because the kind is the fill colour.
    QTextCursor overTheLabel = editor.textCursor();
    overTheLabel.movePosition(QTextCursor::Start);
    overTheLabel.movePosition(QTextCursor::NextCharacter);
    overTheLabel.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, 7);
    overTheLabel.insertText(QStringLiteral("Hello"));

    DocumentBoxes::Kind kind = DocumentBoxes::Kind::Note;
    QVERIFY(DocumentBoxes::boxAt(overTheLabel, &kind) != nullptr);
    QCOMPARE(int(kind), int(DocumentBoxes::Kind::Warning));
}

void TestDocumentBoxes::aBoxSurvivesSavingAndReopeningThePage()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    DocumentRichEdit editor(s.images);
    DocumentBoxes::insert(&editor, DocumentBoxes::Kind::Caution);
    editor.insertPlainText(QStringLiteral("do not exceed 40 bar"));

    // Saved the way the screen saves a draft, and read back the way it reads
    // one: through the repository, not through a copy in memory.
    QVERIFY(s.pages.saveDraft(page.pageId, QStringLiteral("Circular 01"), editor.toHtml()));

    std::optional<DocumentPage> stored;
    QVERIFY(s.pages.findById(page.pageId, &stored));
    QVERIFY(stored.has_value());

    DocumentRichEdit reopened(s.images);
    reopened.setHtml(stored->draftContent);

    QTextCursor inside = reopened.textCursor();
    inside.movePosition(QTextCursor::Start);
    inside.movePosition(QTextCursor::NextCharacter);

    DocumentBoxes::Kind kind = DocumentBoxes::Kind::Note;
    QVERIFY(DocumentBoxes::boxAt(inside, &kind) != nullptr);
    QCOMPARE(int(kind), int(DocumentBoxes::Kind::Caution));
    QVERIFY(reopened.toPlainText().contains(QStringLiteral("do not exceed 40 bar")));
}

void TestDocumentBoxes::aBoxSurvivesPublishing()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    DocumentRichEdit editor(s.images);
    DocumentBoxes::insert(&editor, DocumentBoxes::Kind::Warning);
    editor.insertPlainText(QStringLiteral("live electrical work"));
    QVERIFY(s.pages.saveDraft(page.pageId, QStringLiteral("Circular 01"), editor.toHtml()));

    QVERIFY2(s.publisher.publishPage(page.pageId, QStringLiteral("Second issue"), anyControl(s)),
             "published, which is what the crew will read");

    std::optional<DocumentPage> stored;
    QVERIFY(s.pages.findById(page.pageId, &stored));
    QVERIFY(stored.has_value());

    DocumentPageState state;
    QVERIFY(s.status.stateFor(*stored, /*spaceIsManual=*/false, &state));
    QVERIFY(state.hasPublished);

    DocumentRichEdit asPublished(s.images);
    asPublished.setHtml(state.published.content);

    QTextCursor inside = asPublished.textCursor();
    inside.movePosition(QTextCursor::Start);
    inside.movePosition(QTextCursor::NextCharacter);

    DocumentBoxes::Kind kind = DocumentBoxes::Kind::Note;
    QVERIFY2(DocumentBoxes::boxAt(inside, &kind) != nullptr,
             "a box that vanished on publishing would take its warning with it");
    QCOMPARE(int(kind), int(DocumentBoxes::Kind::Warning));
}

void TestDocumentBoxes::theWordsInABoxAreFoundBySearch()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    DocumentRichEdit editor(s.images);
    DocumentBoxes::insert(&editor, DocumentBoxes::Kind::Warning);
    editor.insertPlainText(QStringLiteral("snapback zone"));
    QVERIFY(s.pages.saveDraft(page.pageId, QStringLiteral("Circular 01"), editor.toHtml()));
    QVERIFY(s.publisher.publishPage(page.pageId, QStringLiteral("Second issue"),
                                    anyControl(s)));

    // The index holds plain text, which is exactly why the box's words are in
    // it: the text inside a one-cell table is ordinary text.
    QList<DocumentSearchQuery::Hit> hits;
    QVERIFY(s.search.run(QStringLiteral("snapback"), &hits));
    QVERIFY2(!hits.isEmpty(), "a warning nobody can search for is a warning nobody finds");
}

void TestDocumentBoxes::compareSeesTheWordsInABox()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));

    DocumentRichEdit before(images);
    DocumentBoxes::insert(&before, DocumentBoxes::Kind::Warning);
    before.insertPlainText(QStringLiteral("wear a harness"));

    DocumentRichEdit after(images);
    DocumentBoxes::insert(&after, DocumentBoxes::Kind::Warning);
    after.insertPlainText(QStringLiteral("wear a harness and a line"));

    // Compare works on the blocks of plain text, so what it sees of a box is
    // the words in it — which is what a reviewer needs to see changing.
    QVERIFY(DocumentBlocks::plainText(after.toHtml()).contains(QStringLiteral("harness")));

    const DocumentDiff::Result result =
        DocumentDiff::compare(before.toHtml(), after.toHtml());
    QVERIFY2(!result.isUnchanged(), "a change inside a box is a change Compare reports");
}

void TestDocumentBoxes::aBoxSurvivesTheWordPasteCleaner()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    DocumentBoxes::insert(&editor, DocumentBoxes::Kind::Note);
    editor.insertPlainText(QStringLiteral("for information only"));

    // §5: "survive ... Word paste". A box copied from one page and pasted
    // into another goes through the cleaner, which strips Word's fonts and
    // colours — and must not strip the one colour that carries the kind.
    const QString cleaned = WordPasteCleaner::clean(editor.toHtml());

    QTextDocument pasted;
    pasted.setHtml(cleaned);
    QTextCursor inside(&pasted);
    inside.movePosition(QTextCursor::Start);
    inside.movePosition(QTextCursor::NextCharacter);

    DocumentBoxes::Kind kind = DocumentBoxes::Kind::Warning;
    QVERIFY2(DocumentBoxes::boxAt(inside, &kind) != nullptr, qPrintable(cleaned));
    QCOMPARE(int(kind), int(DocumentBoxes::Kind::Note));
    QVERIFY(pasted.toPlainText().contains(QStringLiteral("for information only")));
}

void TestDocumentBoxes::changingTheKindKeepsTheText()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    DocumentBoxes::insert(&editor, DocumentBoxes::Kind::Warning);
    editor.insertPlainText(QStringLiteral("hot surface"));

    DocumentBoxes::changeKind(&editor, DocumentBoxes::Kind::Caution);

    DocumentBoxes::Kind kind = DocumentBoxes::Kind::Note;
    QVERIFY(DocumentBoxes::boxAt(editor.textCursor(), &kind) != nullptr);
    QCOMPARE(int(kind), int(DocumentBoxes::Kind::Caution));
    QVERIFY2(editor.toPlainText().contains(QStringLiteral("hot surface")),
             "changing the kind is not retyping the warning");
}

void TestDocumentBoxes::removingTheBoxKeepsTheText()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    DocumentBoxes::insert(&editor, DocumentBoxes::Kind::Note);
    editor.insertPlainText(QStringLiteral("tank entry permit required"));

    DocumentBoxes::remove(&editor);

    QVERIFY2(editor.toPlainText().contains(QStringLiteral("tank entry permit required")),
             "§5: removing keeps the text");

    QTextCursor inside = editor.textCursor();
    inside.movePosition(QTextCursor::Start);
    QVERIFY2(DocumentBoxes::boxAt(inside) == nullptr, "and the box itself is gone");
}


void TestDocumentBoxes::aBoxSpansTheTextWidthHoweverShortTheText()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));

    for (const DocumentBoxes::Kind kind :
         {DocumentBoxes::Kind::Warning, DocumentBoxes::Kind::Caution,
          DocumentBoxes::Kind::Note}) {
        DocumentRichEdit editor(images);
        DocumentBoxes::insert(&editor, kind);
        editor.insertPlainText(QStringLiteral("No."));

        QTextTable* box = DocumentBoxes::boxAt(editor.textCursor());
        QVERIFY(box != nullptr);
        const QTextLength width = box->format().width();
        QCOMPARE(int(width.type()), int(QTextLength::PercentageLength));
        QCOMPARE(width.rawValue(), 100.0);
    }
}

void TestDocumentBoxes::theRightClickItemsAppearOnlyInsideABox()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    editor.setPlainText(QStringLiteral("an ordinary paragraph"));

    {
        QMenu menu;
        DocumentBoxes::addItemsTo(&menu, &editor);
        QVERIFY2(menu.isEmpty(),
                 "an ordinary paragraph's menu says nothing about boxes");
    }

    DocumentBoxes::insert(&editor, DocumentBoxes::Kind::Warning);
    {
        QMenu menu;
        DocumentBoxes::addItemsTo(&menu, &editor);
        QVERIFY2(!menu.isEmpty(), "inside a box, the menu offers the box's own items");

        // The other two kinds, and Remove — not the kind it already is.
        QStringList offered;
        for (QAction* action : menu.findChildren<QAction*>()) {
            offered.append(action->text());
        }
        const QString all = offered.join(QStringLiteral("|"));
        QVERIFY2(all.contains(QStringLiteral("Caution")), qPrintable(all));
        QVERIFY2(all.contains(QStringLiteral("Note")), qPrintable(all));
    }
}

QTEST_MAIN(TestDocumentBoxes)
#include "tst_DocumentBoxes.moc"
