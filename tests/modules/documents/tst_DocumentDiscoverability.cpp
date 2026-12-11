#include "DocumentHistoryTestSupport.h"

#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentColumnLayout.h"
#include "modules/documents/ui/DocumentPageOutline.h"
#include "modules/documents/ui/DocumentSideColumn.h"
#include "modules/documents/ui/DocumentDetailPresenter.h"
#include "modules/documents/ui/DocumentDetailView.h"
#include "modules/documents/ui/DocumentLibraryPanel.h"
#include "modules/documents/ui/DocumentLibrarySelector.h"
#include "modules/documents/ui/DocumentLibraryTargets.h"
#include "modules/documents/ui/DocumentLibraryToolbar.h"
#include "modules/documents/ui/DocumentLibraryTree.h"
#include "modules/documents/ui/DocumentOverviewView.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentTreeMenu.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QAction>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSplitter>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>
#include <QtTest>

#include <optional>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **documents-discoverability-spec.md §8.**
//
// The two bugs §1 records are proved first — each of these two cases was run
// against the code as it stood before the fix and failed there:
//
//   FAIL!  : aManualWithSectionsDoesNotSayItHasNone()
//            (a manual with a section said: This document has no pages yet.)
//   FAIL!  : aFoldedAttachmentsPanelCanBeReopened()
//            'fold->isVisibleTo(&screen)' returned FALSE
//
// The rest is §3's toolbar, §4's words, §5's middle column and §6's panels.
// At the widget level on purpose: what each control *does* is tested in the
// repository suites beside it, and what is asserted here is that a reader can
// find it.
class TestDocumentDiscoverability : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §1's two bugs.
    void aManualWithSectionsDoesNotSayItHasNone();
    void aFoldedAttachmentsPanelCanBeReopened();

    // §3.
    void everyNewItemSaysWhereItWillCreate();
    void theToolbarIsGreyedOnAReadOnlyLibrary();
    void creatingFromTheToolbarLandsWhereTheItemSaid();

    // §4.
    void aManualNeverSaysPageAndACollectionAlwaysDoes();

    // §5.
    void anEmptyManualSaysSoAndOffersANewSection();
    void aFolderShowsWhatIsInItAndAnEmptyLibrarySaysSo();

    // documents-editor-fixes-spec.md §3.6: the invitation and the buttons it
    // is telling the reader about, together.
    void theInvitationSitsBesideItsButtons();

    // §6.
    void draggingAColumnShutFoldsItAndLeavesItsStrip();
    void resetLayoutOpensBothSidePanels();
    void aFoldSurvivesARestart();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // The tree, on the heap: DocumentLibraryPanel takes it into its own
    // layout, and a stack copy would then be deleted twice.
    DocumentLibraryTree* newTree(Stack& s)
    {
        auto* tree = new DocumentLibraryTree(s.folders, s.folderMoves, s.folderRemovals,
                                             s.spaces, s.spaceWrites, s.standardApplier,
                                             s.standardFolders, s.pages, s.moves,
                                             s.pageRemovals, s.revisions, s.publisher,
                                             s.status, s.filePublisher, s.lookups, s.creation);
        tree->setLibrary(QString());
        return tree;
    }

    static QTreeWidget* treeWidgetOf(DocumentLibraryTree* tree)
    {
        return tree->findChild<QTreeWidget*>(QStringLiteral("documentLibraryTree"));
    }

    // The text of a New ▾ item by object name, so a test reads as the words
    // on screen rather than as an index into a menu.
    static QString itemText(DocumentLibraryToolbar* toolbar, const QString& objectName)
    {
        for (QAction* action : toolbar->newItems() + toolbar->moreItems()) {
            if (action->objectName() == objectName) {
                return action->isVisible() ? action->text() : QString();
            }
        }
        return QString();
    }

    static QAction* itemNamed(DocumentLibraryToolbar* toolbar, const QString& objectName)
    {
        for (QAction* action : toolbar->newItems() + toolbar->moreItems()) {
            if (action->objectName() == objectName) {
                return action;
            }
        }
        return nullptr;
    }

    QString       m_connectionName;
    QString       m_vesselId;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentDiscoverability::init()
{
    m_connectionName = QStringLiteral("docdiscover_%1").arg(QTest::currentTestFunction());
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

void TestDocumentDiscoverability::cleanup()
{
    DocumentWidgetState::setSettingsFileOverride(QString());
    closeDatabase(m_connectionName);
}

void TestDocumentDiscoverability::aManualWithSectionsDoesNotSayItHasNone()
{
    Stack s(database(), officeContext());

    QString manualId;
    QVERIFY(addDocument(s, QStringLiteral("SMS"), SpaceKind::Manual, &manualId));
    QVERIFY(s.pages.create(manualId, QString(), QStringLiteral("Office")));

    DocumentLibraryTree*    tree = newTree(s);
    DocumentDetailView      detail(s.images);
    DocumentAttachmentPanel attachments(s.attachments);
    DocumentDetailPresenter presenter(s.spaces, s.pages, s.status, s.filePublisher,
                                      s.revisions, s.lookups, s.registerReader, tree,
                                      &detail, &attachments, nullptr);

    QTreeWidget* widget = treeWidgetOf(tree);
    QVERIFY(widget != nullptr);
    widget->setCurrentItem(widget->topLevelItem(0));
    presenter.selected(tree->selectedNode());
    QVERIFY2(tree->selectedNode().isDocument(), "the manual, not a section of it");

    // §1: this is the bug. The manual has a section, so nothing on screen
    // may claim it has none.
    for (QLabel* label : detail.findChildren<QLabel*>()) {
        if (!label->isVisibleTo(&detail)) {
            continue;
        }
        QVERIFY2(!label->text().contains(QStringLiteral("no pages yet")),
                 qPrintable(QStringLiteral("a manual with a section said: %1")
                                .arg(label->text())));
        QVERIFY2(!label->text().contains(QStringLiteral("no sections yet")),
                 qPrintable(QStringLiteral("a manual with a section said: %1")
                                .arg(label->text())));
    }

    // §5: what it shows instead is the table of contents.
    auto* contents = detail.findChild<QTreeWidget*>(QStringLiteral("overviewContents"));
    QVERIFY(contents != nullptr);
    QCOMPARE(contents->topLevelItemCount(), 1);
    // documents-editor-redesign-spec.md §4: the tree draws the computed
    // section number in front of the stored title, so the first section of
    // a Manual reads "1 Office". The stored title is still "Office".
    QCOMPARE(contents->topLevelItem(0)->text(0), QStringLiteral("1 Office"));

    delete tree;
}

void TestDocumentDiscoverability::aFoldedAttachmentsPanelCanBeReopened()
{
    Stack s(database(), officeContext());
    QVERIFY(addDocument(s, QStringLiteral("SOPEP"), SpaceKind::File, nullptr));

    // A screen, so "visible to" means something: the panel is in a layout.
    // All three on the heap: a widget added to another widget's layout
    // becomes its child and is deleted by it, so stack copies would be
    // deleted twice.
    auto* screen      = new QWidget;
    auto* detail      = new DocumentDetailView(s.images);
    auto* attachments = new DocumentAttachmentPanel(s.attachments);

    auto* row = new QHBoxLayout(screen);
    row->addWidget(detail);
    row->addWidget(attachments);

    DocumentLibraryTree*    tree = newTree(s);
    DocumentDetailPresenter presenter(s.spaces, s.pages, s.status, s.filePublisher,
                                      s.revisions, s.lookups, s.registerReader, tree,
                                      detail, attachments, nullptr);

    presenter.selected(tree->selectedNode());

    // §6: "A folded panel leaves a visible strip on its edge with a labelled
    // button … the count always shown, so files are never invisible." Before
    // the fix the whole column was hidden whenever a page was not what was
    // selected, so there was nothing left to click.
    auto* fold = attachments->findChild<QToolButton*>(QStringLiteral("attachmentsFoldButton"));
    QVERIFY(fold != nullptr);
    QVERIFY2(fold->isVisibleTo(screen),
             "the strip must stay reachable so the column can be brought back");
    QVERIFY2(fold->text().contains(QStringLiteral("Attachments")),
             qPrintable(QStringLiteral("the strip says what it is: %1").arg(fold->text())));

    // §6: "and then the strip says why".
    QVERIFY2(fold->toolTip().contains(QStringLiteral("File document")),
             qPrintable(QStringLiteral("the strip says why: %1").arg(fold->toolTip())));

    delete screen;
    delete tree;
}

void TestDocumentDiscoverability::everyNewItemSaysWhereItWillCreate()
{
    Stack s(database(), officeContext());

    QString folderId;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("Office"), &folderId));
    QString manualId;
    QVERIFY(addDocumentIn(s, QString(), folderId, QStringLiteral("Deck Manual"),
                          SpaceKind::Manual, &manualId));
    QVERIFY(s.pages.create(manualId, QString(), QStringLiteral("Mooring")));

    DocumentLibraryTree* tree = newTree(s);
    auto*                panel =
        new DocumentLibraryPanel(new DocumentLibrarySelector(s.scope), tree);
    DocumentLibraryToolbar* toolbar = panel->toolbar();
    QVERIFY(toolbar != nullptr);

    QTreeWidget* widget = treeWidgetOf(tree);
    QVERIFY(widget != nullptr);

    // Nothing selected → the top of the library (§3's last target rule).
    // Asked of the pure target logic, because the tree always has a row
    // selected once it has contents.
    const DocumentLibraryTargets top = DocumentLibraryTargets::forSelection(
        DocumentLibraryNode(), tree->contents(), {});
    QVERIFY(top.folderId.isEmpty());
    QCOMPARE(top.folderLabel(), QStringLiteral("the top of the library"));

    // A folder selected → inside it.
    widget->setCurrentItem(widget->topLevelItem(0));
    QVERIFY(tree->selectedNode().isFolder());
    QCOMPARE(itemText(toolbar, QStringLiteral("toolbarNewFolderAction")),
             QStringLiteral("New folder in 'Office'"));
    QCOMPARE(itemText(toolbar, QStringLiteral("toolbarNewManualAction")),
             QStringLiteral("New Manual in 'Office'…"));
    QVERIFY2(itemText(toolbar, QStringLiteral("toolbarNewChildAction")).isEmpty(),
             "no section item on a folder: a folder holds documents");

    // The document selected → the folder that holds it, and its own sections.
    QTreeWidgetItem* manualItem = widget->topLevelItem(0)->child(0);
    QVERIFY(manualItem != nullptr);
    widget->setCurrentItem(manualItem);
    QVERIFY(tree->selectedNode().isDocument());
    QCOMPARE(itemText(toolbar, QStringLiteral("toolbarNewFolderAction")),
             QStringLiteral("New folder in 'Office'"));
    QCOMPARE(itemText(toolbar, QStringLiteral("toolbarNewChildAction")),
             QStringLiteral("New section in 'Deck Manual'"));
    QVERIFY2(itemText(toolbar, QStringLiteral("toolbarNewGrandChildAction")).isEmpty(),
             "nothing to be under until a section is selected");

    // A section selected → the same folder, the same document, and now a
    // subsection under the section itself.
    //
    // The manual's row is read again rather than reused: opening a document
    // loads its sections, which rebuilds the tree, so every item pointer
    // taken before that line is gone. Its row is the selected one still.
    QTreeWidgetItem* openedManual = widget->currentItem();
    QVERIFY(openedManual != nullptr);
    QTreeWidgetItem* sectionItem = openedManual->child(0);
    QVERIFY(sectionItem != nullptr);
    widget->setCurrentItem(sectionItem);
    QVERIFY(tree->selectedNode().isPage());
    QCOMPARE(itemText(toolbar, QStringLiteral("toolbarNewFolderAction")),
             QStringLiteral("New folder in 'Office'"));
    QCOMPARE(itemText(toolbar, QStringLiteral("toolbarNewChildAction")),
             QStringLiteral("New section in 'Deck Manual'"));
    QCOMPARE(itemText(toolbar, QStringLiteral("toolbarNewGrandChildAction")),
             QStringLiteral("New subsection under '1 Mooring'"));

    // §3: a Collection says page, not section — the same menu, the document's
    // own word.
    QString collectionId;
    QVERIFY(addDocument(s, QStringLiteral("Circulars 2026"), SpaceKind::Collection,
                        &collectionId));
    tree->reload();
    tree->select(collectionId, /*isFolder=*/false);
    QCOMPARE(itemText(toolbar, QStringLiteral("toolbarNewChildAction")),
             QStringLiteral("New page in 'Circulars 2026'"));

    // §3: and no section item at all on a File document, which is the file.
    QString fileId;
    QVERIFY(addDocument(s, QStringLiteral("SOPEP"), SpaceKind::File, &fileId));
    tree->reload();
    tree->select(fileId, /*isFolder=*/false);
    QVERIFY2(itemText(toolbar, QStringLiteral("toolbarNewChildAction")).isEmpty(),
             "a File document holds no pages");

    delete panel;
}

void TestDocumentDiscoverability::theToolbarIsGreyedOnAReadOnlyLibrary()
{
    // A vessel looking at the Company library: §3 says greyed, with a
    // tooltip — not hidden, so the reader can see the action exists and read
    // why it is not available.
    Stack office(database(), officeContext());
    QVERIFY(addDocument(office, QStringLiteral("SMS"), SpaceKind::Manual, nullptr));

    Stack vessel(database(), vesselContext(m_vesselId, QStringLiteral("9074729")));

    DocumentLibraryTree* tree  = newTree(vessel);
    auto*                panel = new DocumentLibraryPanel(
        new DocumentLibrarySelector(vessel.scope), tree);
    DocumentLibraryToolbar* toolbar = panel->toolbar();

    QVERIFY2(!tree->libraryEditable(), "a vessel may not change the Company library");

    for (const QString& name :
         {QStringLiteral("toolbarNewFolderAction"), QStringLiteral("toolbarNewManualAction"),
          QStringLiteral("toolbarNewCollectionAction"), QStringLiteral("toolbarNewFileAction"),
          QStringLiteral("toolbarRenameAction"), QStringLiteral("toolbarDeleteAction")}) {
        QAction* action = itemNamed(toolbar, name);
        QVERIFY2(action != nullptr, qPrintable(name));
        QVERIFY2(!action->isEnabled(), qPrintable(QStringLiteral("%1 must be greyed").arg(name)));
        QVERIFY2(action->toolTip().contains(QStringLiteral("read-only")),
                 qPrintable(QStringLiteral("%1 must say why: %2").arg(name, action->toolTip())));
    }

    // §6: Reset layout is never greyed. It changes nothing in the database,
    // and it is the way back from a panel folded into a strip.
    QAction* reset = itemNamed(toolbar, QStringLiteral("toolbarResetLayoutAction"));
    QVERIFY(reset != nullptr);
    QVERIFY(reset->isEnabled());

    delete panel;
}

void TestDocumentDiscoverability::creatingFromTheToolbarLandsWhereTheItemSaid()
{
    // §8: "creating from it lands where the item said." The dialogs are not
    // driven here — what is asserted is that the toolbar's target and the
    // write agree, which is the thing §1 got wrong: the menu offered pages of
    // a manual while the reader meant a folder of the library.
    Stack s(database(), officeContext());

    QString folderId;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("Office"), &folderId));
    QString manualId;
    QVERIFY(addDocumentIn(s, QString(), folderId, QStringLiteral("Deck Manual"),
                          SpaceKind::Manual, &manualId));
    QVERIFY(s.pages.create(manualId, QString(), QStringLiteral("Mooring")));

    DocumentLibraryTree* tree = newTree(s);
    tree->select(manualId, /*isFolder=*/false);

    // With the manual selected, "New folder in 'Office'" must put the folder
    // in Office — not inside the manual, and not at the top of the library.
    const DocumentLibraryTargets targets = tree->targets();
    QCOMPARE(targets.folderId, folderId);
    QCOMPARE(targets.documentId, manualId);

    QString createdId;
    QVERIFY(s.folders.create(QString(), targets.folderId, QStringLiteral("MLC"), &createdId));

    QList<DocumentFolder> folders;
    QVERIFY(s.folders.list(QString(), &folders));
    bool found = false;
    for (const DocumentFolder& folder : folders) {
        if (folder.id == createdId) {
            QCOMPARE(folder.parentId, folderId);
            found = true;
        }
    }
    QVERIFY2(found, "the folder landed in the folder the item named");

    // And with a section selected, the target is still that same folder —
    // §3's rule, and the whole of §1's first row.
    tree->reload();
    QTreeWidget* widget = treeWidgetOf(tree);
    QVERIFY(widget != nullptr);
    tree->select(manualId, /*isFolder=*/false);
    QTreeWidgetItem* manualItem = nullptr;
    for (QTreeWidgetItem* item : widget->findItems(QString(), Qt::MatchContains
                                                                  | Qt::MatchRecursive)) {
        if (item->text(0) == QStringLiteral("Deck Manual")) {
            manualItem = item;
        }
    }
    QVERIFY(manualItem != nullptr);
    QVERIFY(manualItem->childCount() > 0);
    widget->setCurrentItem(manualItem->child(0));
    QVERIFY(tree->selectedNode().isPage());
    QCOMPARE(tree->targets().folderId, folderId);

    delete tree;
}

void TestDocumentDiscoverability::aManualNeverSaysPageAndACollectionAlwaysDoes()
{
    // §8: "no 'page' in any Manual menu, button or message (search the
    // strings); Collection still says 'page'."
    QWidget host;

    DocumentTreeMenu menu(&host);
    menu.update(/*hasSpace=*/true, /*hasPage=*/true, /*editable=*/true, /*withdrawing=*/true,
                SpaceKind::Manual);
    for (QAction* action : menu.findChildren<QAction*>()) {
        QVERIFY2(!action->text().contains(QStringLiteral("page"), Qt::CaseInsensitive),
                 qPrintable(QStringLiteral("a manual's menu said: %1").arg(action->text())));
    }
    QCOMPARE(menu.findChild<QAction*>(QStringLiteral("newPageAction"))->text(),
             QStringLiteral("New section"));
    QCOMPARE(menu.findChild<QAction*>(QStringLiteral("newChildPageAction"))->text(),
             QStringLiteral("New subsection"));
    QCOMPARE(menu.findChild<QAction*>(QStringLiteral("deletePageAction"))->text(),
             QStringLiteral("Delete section…"));

    // The same menu on a Collection still says page, because that is what a
    // collection holds.
    menu.update(/*hasSpace=*/true, /*hasPage=*/true, /*editable=*/true, /*withdrawing=*/false,
                SpaceKind::Collection);
    QCOMPARE(menu.findChild<QAction*>(QStringLiteral("newPageAction"))->text(),
             QStringLiteral("New page"));
    QCOMPARE(menu.findChild<QAction*>(QStringLiteral("deletePageAction"))->text(),
             QStringLiteral("Delete page…"));

    // The words themselves, which everything above is built from (§4).
    QCOMPARE(DocumentWords::child(SpaceKind::Manual), QStringLiteral("section"));
    QCOMPARE(DocumentWords::child(SpaceKind::Collection), QStringLiteral("page"));
    QCOMPARE(DocumentWords::grandChild(SpaceKind::Manual), QStringLiteral("subsection"));
    QCOMPARE(DocumentWords::childCount(SpaceKind::Manual, 1), QStringLiteral("1 section"));
    QCOMPARE(DocumentWords::childCount(SpaceKind::Manual, 3), QStringLiteral("3 sections"));
    QVERIFY2(!DocumentWords::childCount(SpaceKind::Manual, 2).contains(QStringLiteral("(s)")),
             "spelled out, never through %n without a translation file");

    // §6's bar above a page: a section of a manual, a page of a collection.
    Stack s(database(), officeContext());
    QString manualId;
    QVERIFY(addDocument(s, QStringLiteral("SMS"), SpaceKind::Manual, &manualId));
    QString pageId;
    QVERIFY(s.pages.create(manualId, QString(), QStringLiteral("Office"), &pageId));

    DocumentPageView view(s.images);
    DocumentSpace    manual;
    manual.id   = manualId;
    manual.kind = SpaceKind::Manual;

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    QVERIFY(page.has_value());

    DocumentPageState state;
    state.page = *page;
    view.showPage(state, manual, QString(), {QStringLiteral("SMS"), QStringLiteral("Office")},
                  true);
    for (QLabel* label : view.findChildren<QLabel*>()) {
        QVERIFY2(!label->text().contains(QStringLiteral(" page"), Qt::CaseInsensitive),
                 qPrintable(QStringLiteral("a manual's page view said: %1").arg(label->text())));
    }
}

void TestDocumentDiscoverability::anEmptyManualSaysSoAndOffersANewSection()
{
    // §5: "an empty one shows the message with New section" — and only then.
    Stack s(database(), officeContext());

    QString manualId;
    QVERIFY(addDocument(s, QStringLiteral("SMS"), SpaceKind::Manual, &manualId));

    DocumentLibraryTree*    tree = newTree(s);
    DocumentDetailView      detail(s.images);
    DocumentAttachmentPanel attachments(s.attachments);
    DocumentDetailPresenter presenter(s.spaces, s.pages, s.status, s.filePublisher,
                                      s.revisions, s.lookups, s.registerReader, tree,
                                      &detail, &attachments, nullptr);

    tree->select(manualId, /*isFolder=*/false);
    presenter.selected(tree->selectedNode());

    auto* message = detail.findChild<QLabel*>(QStringLiteral("overviewEmptyMessage"));
    QVERIFY(message != nullptr);
    QCOMPARE(message->text(), QStringLiteral("This manual has no sections yet."));

    auto* newChild = detail.findChild<QPushButton*>(QStringLiteral("overviewNewChildButton"));
    QVERIFY(newChild != nullptr);
    QCOMPARE(newChild->text(), QStringLiteral("New section"));
    QVERIFY2(newChild->isVisibleTo(&detail), "the next step is beside the message");

    // §5: a Manual also offers Publish revision… and Revisions… here.
    QVERIFY(detail.findChild<QPushButton*>(QStringLiteral("overviewPublishRevisionButton"))
                ->isVisibleTo(&detail));

    delete tree;
}

// documents-editor-fixes-spec.md §3.6: the invitation sat halfway up an
// empty column with its buttons at the very bottom of the window, far enough
// apart that the sentence and the thing it was asking for did not read as one
// thought.
void TestDocumentDiscoverability::theInvitationSitsBesideItsButtons()
{
    Stack s(database(), officeContext());

    DocumentDetailView detail(s.images);
    detail.resize(700, 600);
    detail.showEmptyLibrary(/*editable=*/true);
    detail.show();
    QVERIFY(QTest::qWaitForWindowExposed(&detail));

    auto* message = detail.findChild<QLabel*>(QStringLiteral("overviewEmptyMessage"));
    auto* newFolder =
        detail.findChild<QPushButton*>(QStringLiteral("overviewNewFolderButton"));
    auto* contents = detail.findChild<QTreeWidget*>(QStringLiteral("overviewContents"));
    QVERIFY(message != nullptr);
    QVERIFY(newFolder != nullptr);
    QVERIFY(contents != nullptr);

    // An empty tree with a header row looks like a list that failed to load,
    // and while it is in the layout it holds the column open.
    QVERIFY2(!contents->isVisibleTo(&detail), "no empty box above the message");

    const QPoint said   = message->mapTo(&detail, QPoint(0, message->height()));
    const QPoint asked  = newFolder->mapTo(&detail, QPoint(0, 0));
    QVERIFY2(asked.y() - said.y() < 60,
             qPrintable(QStringLiteral("the buttons are %1 px below the invitation")
                            .arg(asked.y() - said.y())));
    QVERIFY2(asked.y() < detail.height() / 2,
             qPrintable(QStringLiteral("the buttons are %1 px down a %2 px column")
                            .arg(asked.y())
                            .arg(detail.height())));
}

void TestDocumentDiscoverability::aFolderShowsWhatIsInItAndAnEmptyLibrarySaysSo()
{
    Stack s(database(), officeContext());

    DocumentLibraryTree*    tree = newTree(s);
    DocumentDetailView      detail(s.images);
    DocumentAttachmentPanel attachments(s.attachments);
    DocumentDetailPresenter presenter(s.spaces, s.pages, s.status, s.filePublisher,
                                      s.revisions, s.lookups, s.registerReader, tree,
                                      &detail, &attachments, nullptr);

    // §5: "Empty library: 'This library is empty.' with New folder and New
    // document ▾."
    presenter.refresh();
    auto* heading = detail.findChild<QLabel*>(QStringLiteral("overviewHeading"));
    QVERIFY(heading != nullptr);
    QCOMPARE(heading->text(), QStringLiteral("This library is empty."));
    QVERIFY(detail.findChild<QPushButton*>(QStringLiteral("overviewNewFolderButton"))
                ->isVisibleTo(&detail));
    QVERIFY(detail.findChild<QToolButton*>(QStringLiteral("overviewNewDocumentButton"))
                ->isVisibleTo(&detail));

    // §5: a folder shows "a list of what's in it (folders and documents,
    // with kind and revision)".
    QString folderId;
    QVERIFY(s.folders.create(QString(), QString(), QStringLiteral("Office"), &folderId));
    QVERIFY(s.folders.create(QString(), folderId, QStringLiteral("Forms"), nullptr));
    QString manualId;
    QVERIFY(addDocumentIn(s, QString(), folderId, QStringLiteral("Deck Manual"),
                          SpaceKind::Manual, &manualId));

    tree->reload();
    tree->select(folderId, /*isFolder=*/true);
    presenter.selected(tree->selectedNode());

    auto* contents = detail.findChild<QTreeWidget*>(QStringLiteral("overviewContents"));
    QVERIFY(contents != nullptr);
    QCOMPARE(contents->topLevelItemCount(), 2);
    QCOMPARE(contents->topLevelItem(0)->text(0), QStringLiteral("Forms"));
    QCOMPARE(contents->topLevelItem(1)->text(0), QStringLiteral("Deck Manual"));
    QCOMPARE(contents->topLevelItem(1)->text(1), QStringLiteral("Manual"));
    QVERIFY2(contents->topLevelItem(0)->text(1).isEmpty(),
             "a folder has no kind and no revision");

    delete tree;
}

void TestDocumentDiscoverability::draggingAColumnShutFoldsItAndLeavesItsStrip()
{
    // §6: "dragging a side panel to zero folds it (setCollapsible(false) plus
    // an explicit fold)" — and the strip it leaves carries the count.
    Stack s(database(), officeContext());
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, nullptr));

    DocumentLibraryTree* tree  = newTree(s);
    auto*                panel = new DocumentLibraryPanel(
        new DocumentLibrarySelector(s.scope), tree);
    auto* attachments = new DocumentAttachmentPanel(s.attachments);
    auto* detail      = new DocumentDetailView(s.images);

    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(panel);
    splitter->addWidget(detail);
    // documents-editor-redesign-spec.md §1: the right column holds two
    // sections now — "On this page" and Attachments — so the splitter holds
    // the column and the column holds them.
    auto* side = new DocumentSideColumn(new DocumentPageOutline, attachments);
    splitter->addWidget(side);
    splitter->setSizes(DocumentColumnLayout::defaultWidths());

    // On the heap: it parents itself to the splitter, so a stack copy would
    // be deleted a second time when the splitter went.
    auto* layout = new DocumentColumnLayout(splitter, panel, side);

    QVERIFY2(!splitter->isCollapsible(0), "a column must not be draggable out of existence");
    QVERIFY2(!splitter->isCollapsible(2), "a column must not be draggable out of existence");
    QVERIFY(!panel->isFolded());

    // The gesture: drag the left handle onto the edge. The splitter stops a
    // few pixels short, which §6 reads as a fold.
    splitter->setSizes({0, 940, 260});
    layout->columnsResized(); // what the drag reports
    QVERIFY2(panel->isFolded(), "a column dragged shut folds, leaving its strip");
    QVERIFY(panel->findChild<QToolButton*>(QStringLiteral("foldLibraryButton"))
                ->isVisibleTo(panel));
    QCOMPARE(panel->findChild<QToolButton*>(QStringLiteral("foldLibraryButton"))->text(),
             QStringLiteral("▸ Library"));

    // §6: the attachments strip always shows the count.
    attachments->showFor(QString(), false);
    auto* fold = attachments->findChild<QToolButton*>(QStringLiteral("attachmentsFoldButton"));
    QVERIFY(fold != nullptr);
    QVERIFY2(fold->text().contains(QStringLiteral("(0)")),
             qPrintable(QStringLiteral("the count is on the strip: %1").arg(fold->text())));

    delete splitter;
}

void TestDocumentDiscoverability::resetLayoutOpensBothSidePanels()
{
    Stack s(database(), officeContext());
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, nullptr));

    DocumentLibraryTree* tree  = newTree(s);
    auto*                panel = new DocumentLibraryPanel(
        new DocumentLibrarySelector(s.scope), tree);
    auto* attachments = new DocumentAttachmentPanel(s.attachments);
    auto* detail      = new DocumentDetailView(s.images);

    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(panel);
    splitter->addWidget(detail);
    auto* side = new DocumentSideColumn(new DocumentPageOutline, attachments);
    splitter->addWidget(side);

    // On the heap: it parents itself to the splitter, so a stack copy would
    // be deleted a second time when the splitter went.
    auto* layout = new DocumentColumnLayout(splitter, panel, side);

    panel->setFoldedByUser(true);
    side->setFoldedByUser(true);
    QVERIFY(panel->isFolded());
    QVERIFY2(side->isFolded(), "the column is folded when both its sections are");

    // §6: "⋯ → Reset layout restores the default widths and unfolds both."
    layout->reset();
    QVERIFY2(!panel->isFolded(), "Reset layout opens the library column");
    QVERIFY2(!side->isFolded(), "Reset layout opens the right-hand column");
    QCOMPARE(splitter->sizes().size(), 3);

    // And it forgets the remembered fold, or the next start would put the
    // reader back where they asked not to be.
    QVERIFY(!DocumentWidgetState::foldedState(QStringLiteral("library"), false));
    QVERIFY(!DocumentWidgetState::foldedState(QStringLiteral("attachments"), false));

    delete splitter;
}

void TestDocumentDiscoverability::aFoldSurvivesARestart()
{
    Stack s(database(), officeContext());
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, nullptr));

    {
        auto* panel = new DocumentLibraryPanel(new DocumentLibrarySelector(s.scope),
                                               newTree(s));
        QVERIFY(!panel->isFolded());
        panel->findChild<QToolButton*>(QStringLiteral("foldLibraryButton"))->click();
        QVERIFY(panel->isFolded());
        delete panel;
    }
    {
        // A second screen, as after a restart.
        auto* panel = new DocumentLibraryPanel(new DocumentLibrarySelector(s.scope),
                                               newTree(s));
        QVERIFY2(panel->isFolded(), "the fold state must come back after a restart");

        // …and the strip is what brings it back, which is §1's whole
        // complaint.
        auto* fold = panel->findChild<QToolButton*>(QStringLiteral("foldLibraryButton"));
        QVERIFY(fold->isVisibleTo(panel));
        fold->click();
        QVERIFY(!panel->isFolded());
        delete panel;
    }
}

QTEST_MAIN(TestDocumentDiscoverability)
#include "tst_DocumentDiscoverability.moc"
