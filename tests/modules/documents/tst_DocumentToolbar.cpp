#include "DocumentTestSupport.h"

#include "modules/documents/data/DocumentImageStore.h"
#include "modules/documents/ui/DocumentBoxes.h"
#include "modules/documents/ui/DocumentEditorToolbar.h"
#include "modules/documents/ui/DocumentParagraphStyles.h"
#include "modules/documents/ui/DocumentRichEdit.h"
#include "modules/documents/ui/DocumentTableTools.h"
#include "widgets/IconToolbar.h"
#include "widgets/TableGridPicker.h"

#include <QComboBox>
#include <QMenu>
#include <QTextList>
#include <QTextTable>
#include <QToolButton>
#include <QtTest>

using namespace DocumentTestSupport;

// **The editor's toolbar** (documents-editor-redesign-spec.md §3).
//
// §3 exists because of one sentence in the developer's report: the editor's
// tools are *"not user-friendly or intuitive"*. The four things that were
// actually wrong are listed in DocumentEditorToolbar.h; what §10 asks to be
// tested is the four answers:
//
//   "each action and shortcut; state follows the cursor; overflow at a narrow
//    width keeps every action reachable; contextual table bar appears only in
//    a table and each operation works."
class TestDocumentToolbar : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §3: six groups, every item an icon with a tooltip that names its
    // shortcut.
    void everyGroupIsOnTheBar();
    void everyActionHasATooltipAndTheOnesWithShortcutsSaySo();

    // §3: "each action".
    void boldItalicAndUnderlineChangeTheText();
    void theStyleActionsSetTheParagraphStyle();
    void theListActionsMakeLists();
    void theIndentActionsIndentAList();

    // §3: "Buttons show their state" — following the cursor, not the last
    // click.
    void theTextButtonsFollowTheCursor();
    void theStyleBoxFollowsTheCursor();

    // §3: "A column too narrow for the row moves the right-hand groups into
    // a » menu."
    void aNarrowBarMovesGroupsIntoTheOverflow();
    void everyActionIsStillReachableFromANarrowBar();
    void theOverflowIsHiddenWhenEverythingFits();

    // §3: the contextual table bar, which replaced four buttons that sat
    // there doing nothing.
    void theTableBarIsHiddenOutsideATable();
    void theTableBarAppearsInsideATable();
    void eachTableOperationWorks();
    void theLastRowAndColumnCannotBeDeleted();
    void theSameItemsAreOnTheRightClickMenu();

    // documents-editor-fixes-spec.md §2.3: a Warning / Caution / Note box is
    // a one-cell table, so the table bar offered to add rows to it and to
    // delete it. In a box there is no table bar, no table item on
    // right-click, and no table operation that can change the box.
    void theTableBarStaysHiddenInsideABox();
    void noTableItemIsOfferedOnRightClickInsideABox();
    void noTableOperationCanChangeABox();
    void tabInsideABoxDoesNotAddARow();

    // §3: the 8×8 grid that replaced two "how many rows?" boxes.
    void theGridPickerReportsTheSizeTheMouseIsOver();

private:
    QSqlDatabase& database()
    {
        m_database = QSqlDatabase::database(m_connectionName);
        return m_database;
    }

    // An editor with a toolbar above it, as the page editor assembles them.
    struct Bar {
        QWidget                            host;
        std::unique_ptr<DocumentImageStore> images;
        DocumentRichEdit*                  editor  = nullptr;
        DocumentEditorToolbar*             toolbar = nullptr;
    };
    void build(Bar* bar);

    // Puts the cursor inside a one-cell table, which is what the table bar
    // follows.
    QTextTable* insertATable(Bar& bar, int rows, int columns);

    QSqlDatabase  m_database;
    QString       m_connectionName;
};

void TestDocumentToolbar::init()
{
    m_connectionName = QStringLiteral("toolbar_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentToolbar::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentToolbar::build(Bar* bar)
{
    bar->images = std::make_unique<DocumentImageStore>(database(), QStringLiteral("OFFICE"));
    bar->editor  = new DocumentRichEdit(*bar->images, &bar->host);
    bar->toolbar = new DocumentEditorToolbar(bar->editor, &bar->host);
}

QTextTable* TestDocumentToolbar::insertATable(Bar& bar, int rows, int columns)
{
    QTextCursor cursor = bar.editor->textCursor();
    QTextTable* table  = cursor.insertTable(rows, columns);
    bar.editor->setTextCursor(table->cellAt(0, 0).firstCursorPosition());
    return table;
}

void TestDocumentToolbar::everyGroupIsOnTheBar()
{
    Bar bar;
    build(&bar);

    auto* row = qobject_cast<IconToolbar*>(bar.toolbar->bar());
    QVERIFY(row != nullptr);

    // §3's six: History, Style, Text, Lists, Insert, Boxes.
    for (const QString& name :
         {QStringLiteral("undoAction"), QStringLiteral("redoAction"),
          QStringLiteral("boldAction"), QStringLiteral("italicAction"),
          QStringLiteral("underlineAction"), QStringLiteral("bulletListAction"),
          QStringLiteral("numberListAction"), QStringLiteral("indentAction"),
          QStringLiteral("outdentAction"), QStringLiteral("insertTableAction"),
          QStringLiteral("insertPictureAction"), QStringLiteral("insertLinkAction"),
          QStringLiteral("insertWarningBoxAction"), QStringLiteral("insertCautionBoxAction"),
          QStringLiteral("insertNoteBoxAction")}) {
        bool found = false;
        for (QAction* action : row->allActions()) {
            found = found || action->objectName() == name;
        }
        QVERIFY2(found, qPrintable(name));
    }

    // The style drop-down is a widget rather than a button, because it shows
    // which style the cursor is in.
    QVERIFY(bar.host.findChild<QComboBox*>(QStringLiteral("paragraphStyleCombo")) != nullptr);
}

void TestDocumentToolbar::everyActionHasATooltipAndTheOnesWithShortcutsSaySo()
{
    Bar bar;
    build(&bar);

    auto* row = qobject_cast<IconToolbar*>(bar.toolbar->bar());
    QVERIFY(row != nullptr);

    for (QAction* action : row->allActions()) {
        // §3: "each with a tooltip naming the shortcut". An icon on its own
        // says neither what it does nor how else to do it.
        QVERIFY2(!action->toolTip().isEmpty(), qPrintable(action->objectName()));
        if (!action->shortcut().isEmpty()) {
            const QString keys = action->shortcut().toString(QKeySequence::NativeText);
            QVERIFY2(action->toolTip().contains(keys),
                     qPrintable(QStringLiteral("%1: %2 does not name %3")
                                    .arg(action->objectName(), action->toolTip(), keys)));
        }
    }

    // And the four that §3 names by key really carry them.
    const auto shortcutOf = [&row](const QString& name) {
        for (QAction* action : row->allActions()) {
            if (action->objectName() == name) {
                return action->shortcut();
            }
        }
        return QKeySequence();
    };
    QCOMPARE(shortcutOf(QStringLiteral("boldAction")), QKeySequence(QKeySequence::Bold));
    QCOMPARE(shortcutOf(QStringLiteral("italicAction")), QKeySequence(QKeySequence::Italic));
    QCOMPARE(shortcutOf(QStringLiteral("underlineAction")),
             QKeySequence(QKeySequence::Underline));
    QCOMPARE(shortcutOf(QStringLiteral("insertLinkAction")),
             QKeySequence(Qt::CTRL | Qt::Key_K));
}

void TestDocumentToolbar::boldItalicAndUnderlineChangeTheText()
{
    Bar bar;
    build(&bar);

    auto* bold = bar.toolbar->findChild<QAction*>(QStringLiteral("boldAction"));
    auto* italic = bar.toolbar->findChild<QAction*>(QStringLiteral("italicAction"));
    auto* underline = bar.toolbar->findChild<QAction*>(QStringLiteral("underlineAction"));
    QVERIFY(bold != nullptr);

    bold->trigger();
    italic->trigger();
    underline->trigger();
    bar.editor->insertPlainText(QStringLiteral("heavy"));

    QTextCursor at = bar.editor->textCursor();
    QVERIFY(at.charFormat().fontWeight() >= QFont::Bold);
    QVERIFY(at.charFormat().fontItalic());
    QVERIFY(at.charFormat().fontUnderline());
}

void TestDocumentToolbar::theStyleActionsSetTheParagraphStyle()
{
    Bar bar;
    build(&bar);
    bar.editor->setPlainText(QStringLiteral("Responsibilities"));

    // One action per style, which is also the group's menu form in the
    // overflow — a QComboBox cannot go into a QMenu.
    auto* heading2 = bar.toolbar->findChild<QAction*>(
        QStringLiteral("style%1Action").arg(int(DocumentParagraphStyles::Style::Heading2)));
    QVERIFY(heading2 != nullptr);
    heading2->trigger();

    QCOMPARE(int(DocumentParagraphStyles::styleAt(bar.editor->textCursor())),
             int(DocumentParagraphStyles::Style::Heading2));

    // §4 counts headings by their level, so the level itself has to be set
    // and not merely a bigger font.
    QCOMPARE(bar.editor->textCursor().blockFormat().headingLevel(), 2);
}

void TestDocumentToolbar::theListActionsMakeLists()
{
    Bar bar;
    build(&bar);
    bar.editor->setPlainText(QStringLiteral("check the lashings"));

    auto* bullets = bar.toolbar->findChild<QAction*>(QStringLiteral("bulletListAction"));
    QVERIFY(bullets != nullptr);
    bullets->trigger();
    QVERIFY2(bar.editor->textCursor().currentList() != nullptr, "a bulleted list");

    bar.editor->setPlainText(QStringLiteral("one"));
    auto* numbers = bar.toolbar->findChild<QAction*>(QStringLiteral("numberListAction"));
    numbers->trigger();
    QTextList* list = bar.editor->textCursor().currentList();
    QVERIFY(list != nullptr);
    QCOMPARE(int(list->format().style()), int(QTextListFormat::ListDecimal));
}

void TestDocumentToolbar::theIndentActionsIndentAList()
{
    Bar bar;
    build(&bar);
    bar.editor->setPlainText(QStringLiteral("a point"));
    bar.toolbar->findChild<QAction*>(QStringLiteral("bulletListAction"))->trigger();

    QTextList* list = bar.editor->textCursor().currentList();
    QVERIFY(list != nullptr);
    const int was = list->format().indent();

    bar.toolbar->findChild<QAction*>(QStringLiteral("indentAction"))->trigger();
    QCOMPARE(bar.editor->textCursor().currentList()->format().indent(), was + 1);

    bar.toolbar->findChild<QAction*>(QStringLiteral("outdentAction"))->trigger();
    QCOMPARE(bar.editor->textCursor().currentList()->format().indent(), was);
}

void TestDocumentToolbar::theTextButtonsFollowTheCursor()
{
    Bar bar;
    build(&bar);

    auto* bold = bar.toolbar->findChild<QAction*>(QStringLiteral("boldAction"));
    QVERIFY(bold != nullptr);
    QVERIFY(bold->isCheckable());

    // Bold words, then plain words, then put the cursor back in the bold
    // ones. §3: "Buttons show their state", which means the state of the text
    // under the cursor and not what was last pressed.
    bar.editor->setFontWeight(QFont::Bold);
    bar.editor->insertPlainText(QStringLiteral("DANGER"));
    bar.editor->setFontWeight(QFont::Normal);
    bar.editor->insertPlainText(QStringLiteral(" and then ordinary words"));

    QTextCursor inPlain = bar.editor->textCursor();
    bar.editor->setTextCursor(inPlain);
    QVERIFY2(!bold->isChecked(), "the cursor is in ordinary words");

    QTextCursor inBold = bar.editor->textCursor();
    inBold.setPosition(3);
    bar.editor->setTextCursor(inBold);
    QVERIFY2(bold->isChecked(), "and now in the bold ones");
}

void TestDocumentToolbar::theStyleBoxFollowsTheCursor()
{
    Bar bar;
    build(&bar);

    auto* style = bar.host.findChild<QComboBox*>(QStringLiteral("paragraphStyleCombo"));
    QVERIFY(style != nullptr);

    const auto styleAction = [&bar](DocumentParagraphStyles::Style which) {
        return bar.toolbar->findChild<QAction*>(
            QStringLiteral("style%1Action").arg(int(which)));
    };

    // A heading, then an ordinary paragraph under it.
    bar.editor->setPlainText(QStringLiteral("Mooring"));
    styleAction(DocumentParagraphStyles::Style::Heading1)->trigger();

    QTextCursor writing = bar.editor->textCursor();
    writing.movePosition(QTextCursor::End);
    writing.insertBlock();
    bar.editor->setTextCursor(writing);
    styleAction(DocumentParagraphStyles::Style::Normal)->trigger();
    bar.editor->insertPlainText(QStringLiteral("The deck crew rig the lines."));

    // §3: "state follows the cursor". Into the heading — a real move, which
    // is what a click is.
    QTextCursor inHeading = bar.editor->textCursor();
    inHeading.setPosition(2);
    bar.editor->setTextCursor(inHeading);
    QCOMPARE(style->currentIndex(), int(DocumentParagraphStyles::Style::Heading1));

    // And back down into the paragraph.
    QTextCursor inParagraph = bar.editor->textCursor();
    inParagraph.movePosition(QTextCursor::End);
    bar.editor->setTextCursor(inParagraph);
    QCOMPARE(style->currentIndex(), int(DocumentParagraphStyles::Style::Normal));
}

void TestDocumentToolbar::aNarrowBarMovesGroupsIntoTheOverflow()
{
    Bar bar;
    build(&bar);

    auto* row = qobject_cast<IconToolbar*>(bar.toolbar->bar());
    QVERIFY(row != nullptr);

    row->layOutFor(80); // narrower than any two groups
    QVERIFY2(!row->overflowedGroups().isEmpty(),
             "§3: the right-hand groups move into the » menu");
    QVERIFY2(row->overflowButton()->isVisibleTo(row), "and the » itself appears");

    // From the right: Boxes goes before Insert, and Insert before Lists.
    // They move from the right, so the rightmost group is the last name in
    // the list and is always among those that went.
    QVERIFY2(row->overflowedGroups().last() == QStringLiteral("Boxes"),
             qPrintable(row->overflowedGroups().join(QStringLiteral(", "))));
}

void TestDocumentToolbar::everyActionIsStillReachableFromANarrowBar()
{
    Bar bar;
    build(&bar);

    auto* row = qobject_cast<IconToolbar*>(bar.toolbar->bar());
    QVERIFY(row != nullptr);
    const int wide = row->allActions().size();
    QVERIFY(wide > 0);

    row->layOutFor(60);

    // §3's point: a narrow column used to clip the right-hand end of the row
    // and there was no way to reach what was cut off. Nothing may be lost —
    // whatever is not a button is in the menu.
    QCOMPARE(row->allActions().size(), wide);
    QVERIFY2(!row->overflowedGroups().isEmpty(), "and they are in the menu, not gone");
    QVERIFY(row->overflowButton()->menu() != nullptr);
    QVERIFY2(!row->overflowButton()->menu()->isEmpty(), "the » menu has the groups in it");
}

void TestDocumentToolbar::theOverflowIsHiddenWhenEverythingFits()
{
    Bar bar;
    build(&bar);

    auto* row = qobject_cast<IconToolbar*>(bar.toolbar->bar());
    QVERIFY(row != nullptr);

    row->layOutFor(4000);
    QVERIFY2(row->overflowedGroups().isEmpty(), "nothing is hidden on a wide column");
    QVERIFY2(!row->overflowButton()->isVisibleTo(row),
             "and the » is not there to be wondered about");
}

void TestDocumentToolbar::theTableBarIsHiddenOutsideATable()
{
    Bar bar;
    build(&bar);
    bar.editor->setPlainText(QStringLiteral("ordinary words"));

    QVERIFY(!bar.toolbar->tableTools()->inTable());
    QVERIFY2(!bar.toolbar->tableBar()->isVisibleTo(&bar.host),
             "§3 retired the four table buttons that sat there doing nothing");
}

void TestDocumentToolbar::theTableBarAppearsInsideATable()
{
    Bar bar;
    build(&bar);
    insertATable(bar, 2, 3);

    QVERIFY(bar.toolbar->tableTools()->inTable());
    QVERIFY2(bar.toolbar->tableBar()->isVisibleTo(&bar.host),
             "the table items appear with the table and not before it");
}

void TestDocumentToolbar::eachTableOperationWorks()
{
    Bar bar;
    build(&bar);
    QTextTable* table = insertATable(bar, 2, 2);

    const auto fire = [&bar](const QString& name) {
        auto* action = bar.toolbar->tableTools()->findChild<QAction*>(name);
        QVERIFY2(action != nullptr, qPrintable(name));
        action->trigger();
    };

    fire(QStringLiteral("tableRowBelowAction"));
    QCOMPARE(table->rows(), 3);
    fire(QStringLiteral("tableRowAboveAction"));
    QCOMPARE(table->rows(), 4);
    fire(QStringLiteral("tableColumnRightAction"));
    QCOMPARE(table->columns(), 3);
    fire(QStringLiteral("tableColumnLeftAction"));
    QCOMPARE(table->columns(), 4);

    fire(QStringLiteral("tableDeleteRowAction"));
    QCOMPARE(table->rows(), 3);
    fire(QStringLiteral("tableDeleteColumnAction"));
    QCOMPARE(table->columns(), 3);

    fire(QStringLiteral("tableDeleteTableAction"));
    QVERIFY2(!bar.toolbar->tableTools()->inTable(), "and the whole table can go");
}

void TestDocumentToolbar::theLastRowAndColumnCannotBeDeleted()
{
    Bar bar;
    build(&bar);
    insertATable(bar, 1, 1);

    auto* deleteRow =
        bar.toolbar->tableTools()->findChild<QAction*>(QStringLiteral("tableDeleteRowAction"));
    auto* deleteColumn = bar.toolbar->tableTools()->findChild<QAction*>(
        QStringLiteral("tableDeleteColumnAction"));
    QVERIFY(deleteRow != nullptr);
    QVERIFY(deleteColumn != nullptr);

    // Deleting the only row would leave a table with nothing in it, which is
    // not a thing anybody wants and is not what "Delete table" means.
    QVERIFY2(!deleteRow->isEnabled(), "the last row is not deletable");
    QVERIFY2(!deleteColumn->isEnabled(), "nor the last column");
}

void TestDocumentToolbar::theSameItemsAreOnTheRightClickMenu()
{
    Bar bar;
    build(&bar);
    insertATable(bar, 2, 2);

    QMenu menu;
    bar.toolbar->tableTools()->addItemsTo(&menu);

    // §3: "the same items on right-click". One implementation, two ways to
    // reach it.
    for (const QString& name :
         {QStringLiteral("tableRowAboveAction"), QStringLiteral("tableRowBelowAction"),
          QStringLiteral("tableColumnLeftAction"), QStringLiteral("tableColumnRightAction"),
          QStringLiteral("tableDeleteRowAction"), QStringLiteral("tableDeleteColumnAction"),
          QStringLiteral("tableDeleteTableAction"),
          QStringLiteral("tableHeaderRowAction")}) {
        bool found = false;
        for (QAction* action : menu.actions()) {
            found = found || action->objectName() == name;
        }
        QVERIFY2(found, qPrintable(name));
    }
}

void TestDocumentToolbar::theTableBarStaysHiddenInsideABox()
{
    for (DocumentBoxes::Kind kind : {DocumentBoxes::Kind::Warning,
                                     DocumentBoxes::Kind::Caution,
                                     DocumentBoxes::Kind::Note}) {
        Bar bar;
        build(&bar);
        DocumentBoxes::insert(bar.editor, kind);

        QVERIFY2(DocumentBoxes::boxAt(bar.editor->textCursor()) != nullptr,
                 "the cursor is inside the box");
        QVERIFY2(!bar.toolbar->tableTools()->inTable(),
                 "a box is not a table to anybody writing a manual");
        QVERIFY(!bar.toolbar->tableBar()->isVisibleTo(&bar.host));
    }
}

void TestDocumentToolbar::noTableItemIsOfferedOnRightClickInsideABox()
{
    Bar bar;
    build(&bar);
    DocumentBoxes::insert(bar.editor, DocumentBoxes::Kind::Caution);

    QMenu menu;
    bar.toolbar->tableTools()->addItemsTo(&menu);

    QVERIFY2(menu.actions().isEmpty(),
             "nothing about rows and columns belongs on a Caution box");
}

void TestDocumentToolbar::noTableOperationCanChangeABox()
{
    for (DocumentBoxes::Kind kind : {DocumentBoxes::Kind::Warning,
                                     DocumentBoxes::Kind::Caution,
                                     DocumentBoxes::Kind::Note}) {
        Bar bar;
        build(&bar);
        DocumentBoxes::insert(bar.editor, kind);
        QTest::keyClicks(bar.editor, QStringLiteral("Mind the mooring lines."));

        QTextTable* box = DocumentBoxes::boxAt(bar.editor->textCursor());
        QVERIFY(box != nullptr);

        // Every item §3 offers, fired straight at its action so that a bar
        // that happens to be hidden is no defence.
        for (const QString& name : {QStringLiteral("tableRowAboveAction"),
                                    QStringLiteral("tableRowBelowAction"),
                                    QStringLiteral("tableColumnLeftAction"),
                                    QStringLiteral("tableColumnRightAction"),
                                    QStringLiteral("tableDeleteRowAction"),
                                    QStringLiteral("tableDeleteColumnAction"),
                                    QStringLiteral("tableDeleteTableAction"),
                                    QStringLiteral("tableHeaderRowAction")}) {
            auto* action = bar.toolbar->tableTools()->findChild<QAction*>(name);
            QVERIFY2(action != nullptr, qPrintable(name));
            action->trigger();
        }

        DocumentBoxes::Kind readBack = DocumentBoxes::Kind::Note;
        QTextTable* still = DocumentBoxes::boxAt(bar.editor->textCursor(), &readBack);
        QVERIFY2(still != nullptr, qPrintable(QStringLiteral("the box survived %1")
                                                  .arg(DocumentBoxes::label(kind))));
        QCOMPARE(int(readBack), int(kind));
        QCOMPARE(still->rows(), 1);
        QCOMPARE(still->columns(), 1);
        QCOMPARE(still->format().headerRowCount(), 0);
        QVERIFY(bar.editor->toPlainText().contains(QStringLiteral("mooring lines")));
    }
}

void TestDocumentToolbar::tabInsideABoxDoesNotAddARow()
{
    Bar bar;
    build(&bar);
    DocumentBoxes::insert(bar.editor, DocumentBoxes::Kind::Warning);
    QTest::keyClicks(bar.editor, QStringLiteral("Danger"));

    // Qt moves to the next cell on Tab, and from the last cell it adds a
    // row — which in a one-cell box means a second, empty, unlabelled half.
    QTest::keyClick(bar.editor, Qt::Key_Tab);

    QTextTable* box = DocumentBoxes::boxAt(bar.editor->textCursor());
    QVERIFY2(box != nullptr, "the cursor is still in the box");
    QCOMPARE(box->rows(), 1);
}

void TestDocumentToolbar::theGridPickerReportsTheSizeTheMouseIsOver()
{
    TableGridPicker picker;

    int rows    = 0;
    int columns = 0;
    connect(&picker, &TableGridPicker::chosen, this, [&rows, &columns](int r, int c) {
        rows    = r;
        columns = c;
    });

    // §3 replaced two "how many rows?" boxes with a grid you drag across.
    picker.highlight(3, 4);
    QCOMPARE(picker.highlighted().height(), 3);
    QCOMPARE(picker.highlighted().width(), 4);
}

QTEST_MAIN(TestDocumentToolbar)
#include "tst_DocumentToolbar.moc"
