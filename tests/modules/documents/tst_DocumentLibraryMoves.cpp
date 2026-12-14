#include "DocumentHistoryTestSupport.h"

#include "modules/documents/ui/DocumentLibraryDropTree.h"
#include "modules/documents/ui/DocumentLibraryDrops.h"
#include "modules/documents/ui/DocumentLibraryFilterBox.h"
#include "modules/documents/ui/DocumentLibraryPanel.h"
#include "modules/documents/ui/DocumentLibrarySelector.h"
#include "modules/documents/ui/DocumentLibraryTree.h"
#include "modules/documents/ui/DocumentLibraryTreeBuilder.h"
#include "modules/documents/ui/DocumentLibraryTreeFilter.h"

#include <QApplication>
#include <QInputDialog>
#include <QKeyEvent>
#include <QTimer>
#include <QTreeWidget>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **The library: filter box, + Add section, and drag and drop**
// (documents-editor-redesign-spec.md §8).
//
// §8 is the other half of the developer's report about this screen: there was
// no way to narrow a long tree, no visible way to add a second section to a
// manual, and no way to move anything except through a Move to… dialog.
//
// §10 asks for: "filter; + Add section; drag-and-drop reorder, re-parent and
// folder moves; refused drops change nothing."
class TestDocumentLibraryMoves : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §8: "narrows the tree to folders, documents and sections whose number
    // or title contains the text (case-insensitive), with their parents
    // shown. Esc clears it."
    void theFilterHidesRowsThatDoNotMatch();
    void theFilterKeepsTheParentsOfAMatch();
    void theFilterIgnoresCase();
    void theFilterMatchesASectionNumber();
    void anEmptyFilterShowsEverythingAgain();
    void escapeClearsTheFilterBox();
    void theFilterSurvivesAReload();

    // §8: "+ Add section (Manual) / + Add page (Collection) as the last row
    // of an expanded document."
    void anExpandedManualOffersAddSectionAsItsLastRow();
    void aCollectionOffersAddPage();
    void theAddRowIsNotASelectableThingInTheLibrary();

    // documents-editor-fixes-spec.md §2.1: the row is a button. The old test
    // only checked it was there; these press it.
    void clickingTheAddRowCreatesASectionAndOpensIt();
    void oneClickOnTheAddRowAddsOneSection();
    void theAddRowAsksInTheDocumentsOwnWord();
    void aFileDocumentOpensWhileASectionIsOpen();
    void clickingTheAddRowOnACollectionCreatesAPage();

    // §8's drops, each through the existing move code.
    void droppingASectionOnAnotherMakesItAChild();
    void droppingBetweenTwoSectionsReordersThem();
    void droppingADocumentOnAFolderMovesIt();
    void droppingAFolderOnAFolderMovesIt();

    // §8: "A drop that is not allowed shows a 'no' cursor and does nothing."
    void aSectionCannotBeDroppedIntoAnotherDocument();
    void nothingCanBeDroppedIntoItself();
    void aFolderCannotBeDroppedOnADocument();
    void aRefusedDropChangesNothing();

private:
    QSqlDatabase& database()
    {
        m_database = QSqlDatabase::database(m_connectionName);
        return m_database;
    }

    DocumentLibraryTree* newTree(Stack& s);
    static QTreeWidget*  treeWidgetOf(DocumentLibraryTree* tree);

    // The row for an id, wherever it is in the tree.
    static QTreeWidgetItem* rowFor(QTreeWidget* tree, const QString& id);

    // Every row's text, visible ones only — what the reader sees after a
    // filter.
    static QStringList visibleRows(QTreeWidget* tree);

    // Creating a section asks for its title in a modal QInputDialog, which
    // would stop a test dead. This arms an answer for the next one to open:
    // the text, then Enter. A dialog that never opens fails the test rather
    // than hanging, because the timer gives up.
    static void answerNextTitleDialog(const QString& title);

    // The window title the next title dialog opened with, so a test can
    // read the word the application used.
    static QString s_titleDialogHeading;

    QSqlDatabase  m_database;
    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentLibraryMoves::init()
{
    m_connectionName = QStringLiteral("libmoves_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
    QVERIFY(m_settingsFolder.isValid());
}

void TestDocumentLibraryMoves::cleanup()
{
    closeDatabase(m_connectionName);
}

DocumentLibraryTree* TestDocumentLibraryMoves::newTree(Stack& s)
{
    auto* tree = new DocumentLibraryTree(s.folders, s.folderMoves, s.folderRemovals, s.spaces,
                                         s.spaceWrites, s.standardApplier, s.standardFolders,
                                         s.pages, s.moves, s.pageRemovals, s.revisions,
                                         s.publisher, s.status, s.filePublisher, s.lookups,
                                         s.creation);
    tree->setLibrary(QString());
    return tree;
}

QTreeWidget* TestDocumentLibraryMoves::treeWidgetOf(DocumentLibraryTree* tree)
{
    return tree->findChild<QTreeWidget*>(QStringLiteral("documentLibraryTree"));
}

QTreeWidgetItem* TestDocumentLibraryMoves::rowFor(QTreeWidget* tree, const QString& id)
{
    const QList<QTreeWidgetItem*> rows =
        tree->findItems(QString(), Qt::MatchContains | Qt::MatchRecursive);
    for (QTreeWidgetItem* row : rows) {
        if (DocumentLibraryTreeBuilder::nodeOf(row).id == id) {
            return row;
        }
    }
    return nullptr;
}

QStringList TestDocumentLibraryMoves::visibleRows(QTreeWidget* tree)
{
    QStringList shown;
    const QList<QTreeWidgetItem*> rows =
        tree->findItems(QString(), Qt::MatchContains | Qt::MatchRecursive);
    for (QTreeWidgetItem* row : rows) {
        if (!row->isHidden()) {
            shown.append(row->text(0));
        }
    }
    return shown;
}

void TestDocumentLibraryMoves::theFilterHidesRowsThatDoNotMatch()
{
    Stack s(database(), officeContext());
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, nullptr));
    QVERIFY(addDocument(s, QStringLiteral("Engine Manual"), SpaceKind::Manual, nullptr));
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, nullptr));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    QVERIFY(widget != nullptr);

    tree->applyFilter(QStringLiteral("Engine"));
    const QStringList shown = visibleRows(widget);
    QVERIFY2(shown.filter(QStringLiteral("Engine Manual")).size() == 1,
             qPrintable(shown.join(QStringLiteral(", "))));
    QVERIFY2(shown.filter(QStringLiteral("Deck Manual")).isEmpty(),
             qPrintable(shown.join(QStringLiteral(", "))));
    QVERIFY(shown.filter(QStringLiteral("Circulars")).isEmpty());
}

void TestDocumentLibraryMoves::theFilterKeepsTheParentsOfAMatch()
{
    Stack   s(database(), officeContext());
    QString folderId;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("Shipboard manuals"),
                             &folderId));
    QVERIFY(addDocumentIn(s, QString(), folderId, QStringLiteral("Deck Manual"),
                          SpaceKind::Manual, nullptr));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());

    tree->applyFilter(QStringLiteral("Deck"));
    const QStringList shown = visibleRows(widget);

    // §8: "with their parents shown" — a match torn out of its folder would
    // not say where it is.
    QVERIFY2(!shown.filter(QStringLiteral("Shipboard manuals")).isEmpty(),
             qPrintable(shown.join(QStringLiteral(", "))));
    QVERIFY(!shown.filter(QStringLiteral("Deck Manual")).isEmpty());
}

void TestDocumentLibraryMoves::theFilterIgnoresCase()
{
    Stack s(database(), officeContext());
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, nullptr));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());

    tree->applyFilter(QStringLiteral("dECK"));
    QVERIFY2(!visibleRows(widget).filter(QStringLiteral("Deck Manual")).isEmpty(),
             "§8: case-insensitive");
}

void TestDocumentLibraryMoves::theFilterMatchesASectionNumber()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString first;
    QString second;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &first));
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Mooring"), &second));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->selectPage(manual, second);

    // §8: "whose number or title contains the text". The numbers are §4's,
    // computed and put in front of the title, so the row's own words are
    // what the filter reads — "2" finds the second section.
    tree->applyFilter(QStringLiteral("2 Mooring"));
    QVERIFY2(!visibleRows(widget).filter(QStringLiteral("Mooring")).isEmpty(),
             qPrintable(visibleRows(widget).join(QStringLiteral(", "))));
    QVERIFY(visibleRows(widget).filter(QStringLiteral("General")).isEmpty());
}

void TestDocumentLibraryMoves::anEmptyFilterShowsEverythingAgain()
{
    Stack s(database(), officeContext());
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, nullptr));
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, nullptr));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    const int                            all = visibleRows(widget).size();

    tree->applyFilter(QStringLiteral("Deck"));
    QVERIFY(visibleRows(widget).size() < all);

    tree->applyFilter(QString());
    QCOMPARE(visibleRows(widget).size(), all);
}

void TestDocumentLibraryMoves::escapeClearsTheFilterBox()
{
    DocumentLibraryFilterBox box;
    box.setText(QStringLiteral("Mooring"));

    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&box, &escape);

    // §8: "Esc clears it." A filter you cannot get out of with the key
    // everybody tries is worse than no filter.
    QVERIFY(box.text().isEmpty());
    QVERIFY2(escape.isAccepted(), "and the key does not go on to do anything else");
}

void TestDocumentLibraryMoves::theFilterSurvivesAReload()
{
    Stack s(database(), officeContext());
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, nullptr));
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, nullptr));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());

    tree->applyFilter(QStringLiteral("Deck"));
    QVERIFY(visibleRows(widget).filter(QStringLiteral("Circulars")).isEmpty());

    // A reload rebuilds every row. Without the filter being re-applied, the
    // whole library would come back with the box still full of text.
    tree->reload();
    QVERIFY2(visibleRows(widget).filter(QStringLiteral("Circulars")).isEmpty(),
             qPrintable(visibleRows(widget).join(QStringLiteral(", "))));
}

void TestDocumentLibraryMoves::anExpandedManualOffersAddSectionAsItsLastRow()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->selectPage(manual, section);

    QTreeWidgetItem* document = rowFor(widget, manual);
    QVERIFY(document != nullptr);
    QVERIFY(document->childCount() >= 2);

    QTreeWidgetItem* last = document->child(document->childCount() - 1);
    QVERIFY2(last->text(0).contains(QStringLiteral("+ Add")), qPrintable(last->text(0)));
    QVERIFY2(last->text(0).contains(QStringLiteral("section")), qPrintable(last->text(0)));
}

void TestDocumentLibraryMoves::aCollectionOffersAddPage()
{
    Stack   s(database(), officeContext());
    QString collection;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &collection));
    QString page;
    QVERIFY(s.pages.create(collection, QString(), QStringLiteral("Circular 01"), &page));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->selectPage(collection, page);

    QTreeWidgetItem* document = rowFor(widget, collection);
    QVERIFY(document != nullptr);
    QTreeWidgetItem* last = document->child(document->childCount() - 1);

    // §8 names them differently because a Collection's children are pages
    // and a Manual's are sections — DocumentWords has that distinction.
    QVERIFY2(last->text(0).contains(QStringLiteral("page")), qPrintable(last->text(0)));
}

void TestDocumentLibraryMoves::theAddRowIsNotASelectableThingInTheLibrary()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->selectPage(manual, section);

    QTreeWidgetItem* document = rowFor(widget, manual);
    QTreeWidgetItem* add      = document->child(document->childCount() - 1);

    // It is a button that happens to be a row: no node, so every menu, every
    // count and the middle column go on seeing the sections that exist.
    QCOMPARE(int(DocumentLibraryTreeBuilder::nodeOf(add).kind),
             int(DocumentLibraryNode::Kind::None));
    QCOMPARE(DocumentLibraryTreeBuilder::addRowDocumentId(add), manual);
    QVERIFY2(!add->flags().testFlag(Qt::ItemIsSelectable), "and it cannot be selected");
}

// documents-editor-fixes-spec.md §2.1: the row is a button, so pressing it
// must do what the button says — once, not twice, and not never.
QString TestDocumentLibraryMoves::s_titleDialogHeading;

void TestDocumentLibraryMoves::answerNextTitleDialog(const QString& title)
{
    // Polled rather than fired once: the dialog opens from inside the click,
    // so it is not on screen when this is armed.
    auto* timer = new QTimer;
    timer->setInterval(20);
    auto* tries = new int(0);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, tries, title] {
        if (auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
            s_titleDialogHeading = dialog->windowTitle();
            dialog->setTextValue(title);
            dialog->accept();
            timer->stop();
            delete tries;
            timer->deleteLater();
            return;
        }
        if (++(*tries) > 100) { // two seconds: it is not coming
            timer->stop();
            delete tries;
            timer->deleteLater();
        }
    });
    timer->start();
}


// **The dialog the add row opens must use the document's own word**
// (documents-editor-fixes-spec.md §3.2). The developer pressed
// "+ Add section" under a Manual and was asked by a window titled
// **"New Page"**.
//
// The word was set on DocumentTreeActions by DocumentLibraryTreeMenus, which
// only runs when a *right-click menu* is opened. The add row reaches the
// same code without ever opening a menu, so it asked with whatever kind had
// been set last — and on a fresh screen, with nothing set, that was the
// enum's first value.
//
// Both routes are checked here, because the right-click one was already
// correct and must stay so.
void TestDocumentLibraryMoves::theAddRowAsksInTheDocumentsOwnWord()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString collection;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &collection));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));
    QString page;
    QVERIFY(s.pages.create(collection, QString(), QStringLiteral("Circular 01"), &page));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->resize(360, 480);
    tree->show();
    QVERIFY(QTest::qWaitForWindowExposed(tree.get()));

    // **No menu is opened first** — which is the whole point: pressing the
    // add row is a route of its own.
    const auto pressAddRowUnder = [&](const QString& document) {
        // Opened first, because a document's pages — and so its add row —
        // are only in the tree while it is the one open. Still no menu.
        tree->select(document, /*isFolder=*/false);
        QTreeWidgetItem* row = rowFor(widget, document);
        QVERIFY2(row != nullptr, "the document's row");
        row->setExpanded(true);
        QTreeWidgetItem* add = row->child(row->childCount() - 1);
        QVERIFY2(!DocumentLibraryTreeBuilder::addRowDocumentId(add).isEmpty(), "the add row");
        s_titleDialogHeading.clear();
        answerNextTitleDialog(QStringLiteral("Another"));
        QTest::mouseClick(widget->viewport(), Qt::LeftButton, Qt::KeyboardModifiers(),
                          widget->visualItemRect(add).center());
    };

    pressAddRowUnder(manual);
    QCOMPARE(s_titleDialogHeading, QStringLiteral("New Section"));

    pressAddRowUnder(collection);
    QCOMPARE(s_titleDialogHeading, QStringLiteral("New Page"));
}


// **Clicking another document must open that document**, even when a page of
// a different one is open (documents-editor-fixes-spec.md §2.10).
//
// Found on screen: with a section of a manual open, clicking a File document
// in the tree landed on the **manual's own overview**. Clicking it again did
// nothing; it opened only after some other document had been selected first.
//
// Written against a File document because that is where it was seen, and
// against a Collection too, because the fault is in the selection and not in
// what kind of document it is.
void TestDocumentLibraryMoves::aFileDocumentOpensWhileASectionIsOpen()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));
    QString file;
    QVERIFY(addDocument(s, QStringLiteral("Fleet Instruction 01"), SpaceKind::File, &file));
    QString collection;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &collection));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->resize(360, 480);
    tree->show();
    QVERIFY(QTest::qWaitForWindowExposed(tree.get()));

    const auto clickRow = [&](const QString& id) {
        QTreeWidgetItem* row = rowFor(widget, id);
        QVERIFY2(row != nullptr, qPrintable(QStringLiteral("no row for %1").arg(id)));
        widget->scrollToItem(row);
        QTest::mouseClick(widget->viewport(), Qt::LeftButton, Qt::KeyboardModifiers(),
                          widget->visualItemRect(row).center());
    };

    // A section of the manual is what the screen is showing.
    tree->selectPage(manual, section);
    QCOMPARE(tree->selectedNode().id, section);

    // One click on the File document.
    QSignalSpy announced(tree.get(), &DocumentLibraryTree::nodeSelected);
    clickRow(file);

    QCOMPARE(tree->selectedNode().id, file);
    QVERIFY2(tree->selectedNode().isDocument(), "the file document is what is selected");
    QVERIFY2(announced.size() >= 1, "the screen was told");

    // And the same from a section straight to a Collection.
    tree->selectPage(manual, section);
    QCOMPARE(tree->selectedNode().id, section);
    clickRow(collection);
    QCOMPARE(tree->selectedNode().id, collection);
}

void TestDocumentLibraryMoves::clickingTheAddRowCreatesASectionAndOpensIt()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->selectPage(manual, section);

    tree->resize(360, 480);
    tree->show();
    QVERIFY(QTest::qWaitForWindowExposed(tree.get()));

    QSignalSpy opened(tree.get(), &DocumentLibraryTree::openForEditing);

    QTreeWidgetItem* document = rowFor(widget, manual);
    QVERIFY(document != nullptr);
    QTreeWidgetItem* add = document->child(document->childCount() - 1);
    QVERIFY2(!DocumentLibraryTreeBuilder::addRowDocumentId(add).isEmpty(), "the add row");

    QList<DocumentPage> before;
    QVERIFY(s.pages.listTree(manual, &before));

    answerNextTitleDialog(QStringLiteral("Mooring"));
    QTest::mouseClick(widget->viewport(), Qt::LeftButton, Qt::KeyboardModifiers(),
                      widget->visualItemRect(add).center());

    QList<DocumentPage> after;
    QVERIFY(s.pages.listTree(manual, &after));
    QCOMPARE(after.size(), before.size() + 1);

    // §2.1: "open it with the title selected — exactly as the overview's
    // button does, through the same code."
    QCOMPARE(opened.size(), 1);
}

// One click, one section. The first version selected the document and left
// the creating to a second press that never came.
void TestDocumentLibraryMoves::oneClickOnTheAddRowAddsOneSection()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->selectPage(manual, section);
    tree->resize(360, 480);
    tree->show();
    QVERIFY(QTest::qWaitForWindowExposed(tree.get()));

    for (int press = 0; press < 3; ++press) {
        QTreeWidgetItem* document = rowFor(widget, manual);
        QVERIFY(document != nullptr);
        QTreeWidgetItem* add = document->child(document->childCount() - 1);
        QVERIFY(!DocumentLibraryTreeBuilder::addRowDocumentId(add).isEmpty());
        answerNextTitleDialog(QStringLiteral("Section %1").arg(press + 2));
        QTest::mouseClick(widget->viewport(), Qt::LeftButton, Qt::KeyboardModifiers(),
                          widget->visualItemRect(add).center());
    }

    QList<DocumentPage> after;
    QVERIFY(s.pages.listTree(manual, &after));
    QCOMPARE(after.size(), 4); // the original plus one per press
}

// The same row on a Collection creates a page, through the same code.
void TestDocumentLibraryMoves::clickingTheAddRowOnACollectionCreatesAPage()
{
    Stack   s(database(), officeContext());
    QString collection;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &collection));
    QString page;
    QVERIFY(s.pages.create(collection, QString(), QStringLiteral("Circular 01"), &page));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->selectPage(collection, page);
    tree->resize(360, 480);
    tree->show();
    QVERIFY(QTest::qWaitForWindowExposed(tree.get()));

    QTreeWidgetItem* document = rowFor(widget, collection);
    QTreeWidgetItem* add      = document->child(document->childCount() - 1);
    answerNextTitleDialog(QStringLiteral("Circular 02"));
    QTest::mouseClick(widget->viewport(), Qt::LeftButton, Qt::KeyboardModifiers(),
                      widget->visualItemRect(add).center());

    QList<DocumentPage> after;
    QVERIFY(s.pages.listTree(collection, &after));
    QCOMPARE(after.size(), 2);
}

void TestDocumentLibraryMoves::droppingASectionOnAnotherMakesItAChild()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString first;
    QString second;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &first));
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Mooring"), &second));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->selectPage(manual, first);

    DocumentLibraryDrops drops(s.moves, s.folderMoves, s.spaceWrites);
    QVERIFY(drops.perform(rowFor(widget, second), rowFor(widget, first),
                          DocumentLibraryDropTree::Where::On));

    // §8: "move a section under another section". The move code did it, so
    // the audit columns and the refusals are the same as Move to…'s.
    std::optional<DocumentPage> moved;
    QVERIFY(s.pages.findById(second, &moved));
    QVERIFY(moved.has_value());
    QCOMPARE(moved->parentId, first);
}

void TestDocumentLibraryMoves::droppingBetweenTwoSectionsReordersThem()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString one;
    QString two;
    QString three;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("One"), &one));
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Two"), &two));
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Three"), &three));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->selectPage(manual, one);

    // The third section, dropped above the first.
    DocumentLibraryDrops drops(s.moves, s.folderMoves, s.spaceWrites);
    QVERIFY(drops.perform(rowFor(widget, three), rowFor(widget, one),
                          DocumentLibraryDropTree::Where::Above));

    QList<DocumentPage> order;
    QVERIFY(s.pages.listTree(manual, &order));
    QVERIFY(order.size() >= 3);

    // §8: "reorder sections/pages within a document (renumbering follows)".
    // Nothing had to be renumbered, because §4 computes the numbers from
    // this order — which is the whole point of not storing them.
    QCOMPARE(order.at(0).id, three);
    QCOMPARE(order.at(1).id, one);
    QCOMPARE(order.at(2).id, two);
}

void TestDocumentLibraryMoves::droppingADocumentOnAFolderMovesIt()
{
    Stack   s(database(), officeContext());
    QString folderId;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("Shipboard manuals"),
                             &folderId));
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());

    DocumentLibraryDrops drops(s.moves, s.folderMoves, s.spaceWrites);
    QVERIFY(drops.perform(rowFor(widget, manual), rowFor(widget, folderId),
                          DocumentLibraryDropTree::Where::On));

    std::optional<DocumentSpace> moved;
    QVERIFY(s.spaces.findById(manual, &moved));
    QVERIFY(moved.has_value());
    QCOMPARE(moved->folderId, folderId);
}

void TestDocumentLibraryMoves::droppingAFolderOnAFolderMovesIt()
{
    Stack   s(database(), officeContext());
    QString outer;
    QString inner;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("Manuals"), &outer));
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("Circulars"), &inner));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());

    DocumentLibraryDrops drops(s.moves, s.folderMoves, s.spaceWrites);
    QVERIFY(drops.perform(rowFor(widget, inner), rowFor(widget, outer),
                          DocumentLibraryDropTree::Where::On));

    QList<DocumentFolder> folders;
    QVERIFY(s.folders.list(QString(), &folders));
    for (const DocumentFolder& folder : folders) {
        if (folder.id == inner) {
            QCOMPARE(folder.parentId, outer);
        }
    }
}

void TestDocumentLibraryMoves::aSectionCannotBeDroppedIntoAnotherDocument()
{
    Stack   s(database(), officeContext());
    QString deck;
    QString engine;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &deck));
    QVERIFY(addDocument(s, QStringLiteral("Engine Manual"), SpaceKind::Manual, &engine));
    QString section;
    QVERIFY(s.pages.create(deck, QString(), QStringLiteral("Mooring"), &section));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->selectPage(deck, section);

    DocumentLibraryDrops drops(s.moves, s.folderMoves, s.spaceWrites);

    // Onto the other manual's row: a section of the Deck Manual has no place
    // in the Engine Manual, and its number would mean nothing there.
    QVERIFY2(!drops.allows(rowFor(widget, section), rowFor(widget, engine),
                           DocumentLibraryDropTree::Where::On),
             "§8: within a document only");
}

void TestDocumentLibraryMoves::nothingCanBeDroppedIntoItself()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString parent;
    QString child;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Mooring"), &parent));
    QVERIFY(s.pages.create(manual, parent, QStringLiteral("Responsibilities"), &child));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->selectPage(manual, parent);

    DocumentLibraryDrops drops(s.moves, s.folderMoves, s.spaceWrites);

    QVERIFY2(!drops.allows(rowFor(widget, parent), rowFor(widget, parent),
                           DocumentLibraryDropTree::Where::On),
             "onto itself");
    QVERIFY2(!drops.allows(rowFor(widget, parent), rowFor(widget, child),
                           DocumentLibraryDropTree::Where::On),
             "or into its own subtree, which would take the branch off the tree");
}

void TestDocumentLibraryMoves::aFolderCannotBeDroppedOnADocument()
{
    Stack   s(database(), officeContext());
    QString folderId;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("Manuals"), &folderId));
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());

    DocumentLibraryDrops drops(s.moves, s.folderMoves, s.spaceWrites);
    QVERIFY2(!drops.allows(rowFor(widget, folderId), rowFor(widget, manual),
                           DocumentLibraryDropTree::Where::On),
             "§8: folders move between folders, and a document is not one");
}

void TestDocumentLibraryMoves::aRefusedDropChangesNothing()
{
    Stack   s(database(), officeContext());
    QString deck;
    QString engine;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &deck));
    QVERIFY(addDocument(s, QStringLiteral("Engine Manual"), SpaceKind::Manual, &engine));
    QString section;
    QVERIFY(s.pages.create(deck, QString(), QStringLiteral("Mooring"), &section));

    std::unique_ptr<DocumentLibraryTree> tree(newTree(s));
    QTreeWidget*                         widget = treeWidgetOf(tree.get());
    tree->selectPage(deck, section);

    DocumentLibraryDrops drops(s.moves, s.folderMoves, s.spaceWrites);
    QVERIFY(!drops.perform(rowFor(widget, section), rowFor(widget, engine),
                           DocumentLibraryDropTree::Where::On));

    // §8: "does nothing" — the section is where it was, in the manual it
    // belongs to.
    std::optional<DocumentPage> stayed;
    QVERIFY(s.pages.findById(section, &stayed));
    QVERIFY(stayed.has_value());
    QCOMPARE(stayed->spaceId, deck);
    QVERIFY(stayed->parentId.isEmpty());
}

QTEST_MAIN(TestDocumentLibraryMoves)
#include "tst_DocumentLibraryMoves.moc"
