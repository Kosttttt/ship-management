#include "DocumentHistoryTestSupport.h"

#include "modules/documents/ui/DocumentLibraryDropTree.h"
#include "modules/documents/ui/DocumentLibraryDrops.h"
#include "modules/documents/ui/DocumentLibraryFilterBox.h"
#include "modules/documents/ui/DocumentLibraryPanel.h"
#include "modules/documents/ui/DocumentLibrarySelector.h"
#include "modules/documents/ui/DocumentLibraryTree.h"
#include "modules/documents/ui/DocumentLibraryTreeBuilder.h"
#include "modules/documents/ui/DocumentLibraryTreeFilter.h"

#include <QKeyEvent>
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
