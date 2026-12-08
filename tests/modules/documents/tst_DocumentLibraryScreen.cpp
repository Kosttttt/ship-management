#include "DocumentHistoryTestSupport.h"

#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentFileView.h"
#include "modules/documents/ui/DocumentLibraryMenu.h"
#include "modules/documents/ui/DocumentLibraryPanel.h"
#include "modules/documents/ui/DocumentLibrarySelector.h"
#include "modules/documents/ui/DocumentLibraryTree.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QAction>
#include <QComboBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>
#include <QLabel>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **The three-column screen** (document-library-spec.md §5): the Library
// drop-down, the one tree of folders → documents → pages, the right-click
// menus, the File document view, and both side panels folding and being
// remembered.
//
// At the widget level on purpose. What each control *does* is tested in the
// repository suites beside it — tst_DocumentLibraryFolders,
// tst_DocumentStandardFolders, tst_DocumentFileDocuments — and what is
// asserted here is that the controls exist, show what is there, and are
// greyed where §4 says they must be.
class TestDocumentLibraryScreen : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theLibraryDropDownListsCompanyThenEachVessel();
    void theTreeShowsFoldersThenDocumentsThenPages();
    void selectingADocumentLoadsItsPagesAndNothingElses();
    void theLibraryMenuOffersWhatAppliesToWhatWasClicked();
    void theFileViewShowsTheCurrentVersionAndGreysWhatItMayNotDo();
    void bothSidePanelsFoldAndAreRemembered();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString       m_connectionName;
    QString       m_vesselId;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentLibraryScreen::init()
{
    m_connectionName = QStringLiteral("doclibscreen_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));

    QSqlDatabase db = database();
    m_vesselId      = seedVessel(db, QStringLiteral("v1"), QStringLiteral("V UNO"),
                                 QStringLiteral("9074729"));
    QVERIFY(!m_vesselId.isEmpty());

    // Never the real settings file (CLAUDE.md §10.1): every fold state and
    // divider this suite writes goes into a throwaway folder.
    QVERIFY(m_settingsFolder.isValid());
    DocumentWidgetState::setSettingsFileOverride(
        m_settingsFolder.filePath(QStringLiteral("%1.ini").arg(QTest::currentTestFunction())));
}

void TestDocumentLibraryScreen::cleanup()
{
    DocumentWidgetState::setSettingsFileOverride(QString());
    closeDatabase(m_connectionName);
}

void TestDocumentLibraryScreen::theLibraryDropDownListsCompanyThenEachVessel()
{
    Stack s(database(), officeContext());

    DocumentLibrarySelector selector(s.scope);
    auto* drop = selector.findChild<QComboBox*>(QStringLiteral("librarySelector"));
    QVERIFY2(drop != nullptr, "§5's Library drop-down");
    QCOMPARE(drop->count(), 2); // Company and V UNO
    QCOMPARE(drop->itemText(0), QStringLiteral("Company"));

    // The Company library is the empty vessel id, which is a real answer
    // rather than "nothing chosen".
    QVERIFY(selector.selectedVesselId().isEmpty());

    QSignalSpy chosen(&selector, &DocumentLibrarySelector::libraryChanged);
    selector.select(m_vesselId);
    QCOMPARE(selector.selectedVesselId(), m_vesselId);
    QCOMPARE(chosen.size(), 1);
}

void TestDocumentLibraryScreen::theTreeShowsFoldersThenDocumentsThenPages()
{
    Stack s(database(), officeContext());

    QString folder;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("SMS"), &folder));

    QString manual;
    QVERIFY(s.spaceWrites.create(QString(), folder, QStringLiteral("Deck Manual"),
                                 SpaceKind::Manual, QString(), &manual));
    QString chapter;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Chapter 2"), &chapter));

    DocumentLibraryTree tree(s.folders, s.folderMoves, s.folderRemovals, s.spaces,
                             s.spaceWrites, s.standardApplier, s.standardFolders, s.pages,
                             s.moves, s.pageRemovals, s.revisions, s.publisher, s.status,
                             s.filePublisher, s.lookups, s.creation);
    tree.setLibrary(QString());

    auto* widget = tree.findChild<QTreeWidget*>(QStringLiteral("documentLibraryTree"));
    QVERIFY(widget != nullptr);
    QCOMPARE(widget->topLevelItemCount(), 1); // the folder

    QTreeWidgetItem* folderItem = widget->topLevelItem(0);
    QCOMPARE(folderItem->text(0), QStringLiteral("SMS"));
    QCOMPARE(folderItem->childCount(), 1);

    // The document, marked with its kind. There are no icon assets in
    // resources/ yet, so the kind is a prefix — a cosmetic gap, not a
    // behavioural one.
    QTreeWidgetItem* documentItem = folderItem->child(0);
    QVERIFY2(documentItem->text(0).contains(QStringLiteral("Deck Manual")),
             qPrintable(documentItem->text(0)));

    // Opening the document re-reads the tree, so the items above are gone
    // and the document's row is looked up again.
    tree.selectPage(manual, chapter);
    QCOMPARE(tree.currentDocument().id, manual);

    QTreeWidgetItem* openedDocument = widget->topLevelItem(0)->child(0);
    // Two rows, not one: the section, and
    // documents-editor-redesign-spec.md §8's "+ Add section" as the last row
    // of an expanded document. The second is a button rather than a thing in
    // the library — it carries no node — which is why only the count here
    // changes and nothing that reads a selection does.
    QCOMPARE(openedDocument->childCount(), 2);
    // documents-editor-redesign-spec.md §4: the row carries the computed
    // section number in front of the stored title — "1 Chapter 2", the first
    // section of the manual, whose own words happen to say "Chapter 2". The
    // stored title is untouched.
    QCOMPARE(openedDocument->child(0)->text(0).trimmed().left(11),
             QStringLiteral("1 Chapter 2"));

    // §5's breadcrumb, which the middle column shows above the page.
    const QStringList trail = tree.trail();
    QCOMPARE(trail.size(), 3);
    QCOMPARE(trail.first(), QStringLiteral("SMS"));
    // §4: the breadcrumb is built from the same numbered titles the tree
    // shows, so the two cannot disagree about what a section is called.
    QCOMPARE(trail.last(), QStringLiteral("1 Chapter 2"));
}

void TestDocumentLibraryScreen::selectingADocumentLoadsItsPagesAndNothingElses()
{
    Stack s(database(), officeContext());

    QString first;
    QString second;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &first));
    QVERIFY(addDocument(s, QStringLiteral("Engine Manual"), SpaceKind::Manual, &second));

    QString firstPage;
    QString secondPage;
    QVERIFY(s.pages.create(first, QString(), QStringLiteral("Deck chapter"), &firstPage));
    QVERIFY(s.pages.create(second, QString(), QStringLiteral("Engine chapter"), &secondPage));

    DocumentLibraryTree tree(s.folders, s.folderMoves, s.folderRemovals, s.spaces,
                             s.spaceWrites, s.standardApplier, s.standardFolders, s.pages,
                             s.moves, s.pageRemovals, s.revisions, s.publisher, s.status,
                             s.filePublisher, s.lookups, s.creation);
    tree.setLibrary(QString());
    tree.selectPage(first, firstPage);

    auto* widget = tree.findChild<QTreeWidget*>(QStringLiteral("documentLibraryTree"));
    QCOMPARE(widget->topLevelItemCount(), 2);

    // **The pages of one document at a time.** Loading every page of every
    // document would be a revision query and an attachment query for each of
    // them on every reload, and a reload happens after every edit.
    int withChildren = 0;
    for (int i = 0; i < widget->topLevelItemCount(); ++i) {
        if (widget->topLevelItem(i)->childCount() > 0) {
            ++withChildren;
        }
    }
    QCOMPARE(withChildren, 1);

    // And a search result in the other document switches which one that is.
    tree.selectPage(second, secondPage);
    QCOMPARE(tree.currentDocument().id, second);
    QCOMPARE(tree.selectedNode().id, secondPage);
}

void TestDocumentLibraryScreen::theLibraryMenuOffersWhatAppliesToWhatWasClicked()
{
    // §5: "Right-click gives what applies." Asserted by name on the menu
    // itself, which is where that is decided — the tree only says what was
    // clicked.
    QWidget             host;
    DocumentLibraryMenu menu(&host);

    DocumentLibraryNode folder;
    folder.kind = DocumentLibraryNode::Kind::Folder;
    folder.id   = QStringLiteral("folder-1");

    menu.update(folder, /*libraryEditable=*/true, /*isCompanyLibrary=*/true,
                /*isOffice=*/true);
    for (const QString& name :
         {QStringLiteral("newFolderAction"), QStringLiteral("newManualAction"),
          QStringLiteral("newCollectionAction"), QStringLiteral("newFileDocumentAction"),
          QStringLiteral("renameLibraryItemAction"), QStringLiteral("moveLibraryItemAction"),
          QStringLiteral("deleteLibraryItemAction")}) {
        auto* action = host.findChild<QAction*>(name);
        QVERIFY2(action != nullptr, qPrintable(name));
        QVERIFY2(action->isEnabled(), qPrintable(name));
    }

    // Standard vessel folders… is the office's, on the Company library.
    auto* standard = host.findChild<QAction*>(QStringLiteral("standardFoldersAction"));
    auto* apply    = host.findChild<QAction*>(QStringLiteral("applyStandardFoldersAction"));
    QVERIFY(standard != nullptr);
    QVERIFY(apply != nullptr);
    QVERIFY(standard->isVisible());
    QVERIFY2(!apply->isVisible(), "there is nothing to apply to in the Company library");

    // Apply standard folders belongs on a vessel library, at the office.
    menu.update(folder, /*libraryEditable=*/true, /*isCompanyLibrary=*/false,
                /*isOffice=*/true);
    QVERIFY(apply->isVisible());

    // And neither is offered on a vessel installation (§4).
    menu.update(folder, /*libraryEditable=*/true, /*isCompanyLibrary=*/false,
                /*isOffice=*/false);
    QVERIFY(!standard->isVisible());
    QVERIFY(!apply->isVisible());

    // On a library this installation may only read, everything that writes
    // is greyed — and the repository refuses it as well.
    menu.update(folder, /*libraryEditable=*/false, /*isCompanyLibrary=*/true,
                /*isOffice=*/false);
    QVERIFY(!host.findChild<QAction*>(QStringLiteral("newFolderAction"))->isEnabled());
    QVERIFY(!host.findChild<QAction*>(QStringLiteral("newManualAction"))->isEnabled());
    QVERIFY(!host.findChild<QAction*>(QStringLiteral("deleteLibraryItemAction"))->isEnabled());
}

void TestDocumentLibraryScreen::theFileViewShowsTheCurrentVersionAndGreysWhatItMayNotDo()
{
    Stack s(database(), officeContext());

    QString document;
    QVERIFY(s.spaceWrites.create(QString(), QString(), QStringLiteral("General Arrangement"),
                                 SpaceKind::File, QString(), &document));
    QVERIFY(s.filePublisher.upload(document, QStringLiteral("GA-1042.pdf"),
                                   QByteArray("drawing"), QStringLiteral("application/pdf"),
                                   QStringLiteral("Rev 3 — approved DNV"),
                                   QStringLiteral("Frames redrawn"), nullptr));
    QVERIFY(s.filePublisher.publish(document, QStringLiteral("Issue 1"), anyControl(s), nullptr));

    std::optional<DocumentSpace> space;
    QVERIFY(s.spaces.findById(document, &space));
    DocumentFileState state;
    QVERIFY(s.filePublisher.stateOf(document, &state));

    DocumentFileView view;
    view.showFor(*space, state, QStringLiteral("Rev 0"),
                 {QStringLiteral("General Arrangement")}, /*editable=*/true);

    auto* fileLine = view.findChild<QLabel*>(QStringLiteral("fileVersionLine"));
    QVERIFY(fileLine != nullptr);
    QVERIFY2(fileLine->text().contains(QStringLiteral("GA-1042.pdf")),
             qPrintable(fileLine->text()));
    QVERIFY2(fileLine->text().contains(QStringLiteral("Rev 3 — approved DNV")),
             qPrintable(fileLine->text()));

    auto* open    = view.findChild<QPushButton*>(QStringLiteral("openFileButton"));
    auto* saveAs  = view.findChild<QPushButton*>(QStringLiteral("saveFileAsButton"));
    auto* upload  = view.findChild<QPushButton*>(QStringLiteral("uploadFileVersionButton"));
    auto* publish = view.findChild<QPushButton*>(QStringLiteral("publishFileButton"));
    auto* history = view.findChild<QPushButton*>(QStringLiteral("fileHistoryButton"));
    QVERIFY(open != nullptr);
    QVERIFY(saveAs != nullptr);
    QVERIFY(upload != nullptr);
    QVERIFY(publish != nullptr);
    QVERIFY(history != nullptr);

    QVERIFY(open->isEnabled());
    QVERIFY(upload->isEnabled());
    QVERIFY2(!publish->isEnabled(), "nothing is pending, so there is nothing to publish");
    QCOMPARE(view.shownVersionId(), state.current->id);

    // An uploaded version turns Publish… on, and the view says so in words
    // as well.
    QVERIFY(s.filePublisher.upload(document, QStringLiteral("GA-1043.pdf"),
                                   QByteArray("newer"), QStringLiteral("application/pdf"),
                                   QString(), QString(), nullptr));
    QVERIFY(s.filePublisher.stateOf(document, &state));
    view.showFor(*space, state, QStringLiteral("Rev 0"),
                 {QStringLiteral("General Arrangement")}, /*editable=*/true);
    QVERIFY(publish->isEnabled());
    QVERIFY(!view.findChild<QLabel*>(QStringLiteral("fileUnpublishedNotice"))->text().isEmpty());

    // Open and Save as… act on what the view is showing, which is the
    // uploaded version — not the published one it describes above it.
    QCOMPARE(view.shownVersionId(), state.pending.last().id);

    // §4: a vessel may read a company document and may not change it. Open
    // and Save as… are not changes.
    view.showFor(*space, state, QStringLiteral("Rev 0"),
                 {QStringLiteral("General Arrangement")}, /*editable=*/false);
    QVERIFY(open->isEnabled());
    QVERIFY(saveAs->isEnabled());
    QVERIFY(!upload->isEnabled());
    QVERIFY(!publish->isEnabled());
}

void TestDocumentLibraryScreen::bothSidePanelsFoldAndAreRemembered()
{
    Stack s(database(), officeContext());
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, nullptr));

    // §5: "Both side panels fold with one click (◂ / ▸) … and the fold state
    // and widths are remembered."
    // On the heap and handed over: the panel takes the two widgets into its
    // own layout, so they are its children to delete.
    {
        auto* selector = new DocumentLibrarySelector(s.scope);
        auto* tree     = new DocumentLibraryTree(
            s.folders, s.folderMoves, s.folderRemovals, s.spaces, s.spaceWrites,
            s.standardApplier, s.standardFolders, s.pages, s.moves, s.pageRemovals,
            s.revisions, s.publisher, s.status, s.filePublisher, s.lookups, s.creation);
        DocumentLibraryPanel panel(selector, tree);

        auto* fold = panel.findChild<QToolButton*>(QStringLiteral("foldLibraryButton"));
        QVERIFY2(fold != nullptr, "the library column folds");
        QVERIFY2(!panel.isFolded(), "open the first time anybody looks at this screen");
        QVERIFY(tree->isVisibleTo(&panel));

        fold->click();
        QVERIFY(panel.isFolded());
        QVERIFY2(!tree->isVisibleTo(&panel), "folded away so the page gets the width");
    }

    // A second screen, as after a restart: folded is where the reader left
    // it.
    {
        auto* selector = new DocumentLibrarySelector(s.scope);
        auto* tree     = new DocumentLibraryTree(
            s.folders, s.folderMoves, s.folderRemovals, s.spaces, s.spaceWrites,
            s.standardApplier, s.standardFolders, s.pages, s.moves, s.pageRemovals,
            s.revisions, s.publisher, s.status, s.filePublisher, s.lookups, s.creation);
        DocumentLibraryPanel panel(selector, tree);
        QVERIFY2(panel.isFolded(), "the fold state must come back after a restart");
    }

    // The Attachments column, the same way. **Its default changed in
    // documents-editor-redesign-spec.md §1**: the section opens whether or
    // not the page has files, because folded-when-empty hid the + Attach
    // file button. So the choice written down here is a fold, not an open,
    // and what the second panel has to honour is that fold.
    {
        DocumentAttachmentPanel attachments(s.attachments);
        auto* fold = attachments.findChild<QToolButton*>(QStringLiteral("attachmentsFoldButton"));
        QVERIFY(fold != nullptr);

        attachments.showFor(QString(), false);
        QVERIFY2(fold->text().startsWith(QStringLiteral("▾")),
                 "§1: open by default, so attaching can be found");
        fold->click(); // folded, which is a choice and is written down
        QVERIFY(fold->text().startsWith(QStringLiteral("◂")));
    }
    {
        DocumentAttachmentPanel attachments(s.attachments);
        attachments.showFor(QString(), false);
        auto* fold = attachments.findChild<QToolButton*>(QStringLiteral("attachmentsFoldButton"));
        QVERIFY2(fold->text().startsWith(QStringLiteral("◂")),
                 "a fold the reader chose outlives the panel");
    }
}

QTEST_MAIN(TestDocumentLibraryScreen)
#include "tst_DocumentLibraryScreen.moc"
