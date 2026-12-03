#include "DocumentAttachmentTestSupport.h"

#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentHistoryDialog.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentSpacePanel.h"
#include "modules/documents/ui/DocumentTreeMenu.h"
#include "modules/documents/ui/DocumentTreePanel.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QAction>
#include <QComboBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QSplitter>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;
using namespace DocumentAttachmentTestSupport;

// The Documents screen after documents-layout-spec.md §2.3 and §2.4: the
// space drop-down, the right-click menu that replaced the button row, the
// foldable attachments section, and the sizes that are remembered.
//
// What the actions **do** is unchanged and is still covered where it was —
// tst_DocumentTree for moving and deleting pages, tst_DocumentAttachments for
// the files. This suite is about the controls having moved without anything
// being lost on the way.
class TestDocumentLayout : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theSpaceDropDownListsEverySpaceAndSelectsOne();
    void theTreeHasEveryActionTheButtonRowHad();
    void theRightClickMenuMovesAPageLikeTheButtonsDid();
    void attachmentsAreFoldedWhenThePageHasNoneAndOpenWhenItDoes();
    void theManualButtonsAreInTheToolbarAboveThePage();
    void aSplitterPositionAndADialogSizeComeBackAfterARestart();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentLayout::init()
{
    m_connectionName = QStringLiteral("doclayout_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));

    // Never the real settings file (CLAUDE.md §10.1): every size and divider
    // this suite writes goes into a throwaway folder.
    QVERIFY(m_settingsFolder.isValid());
    DocumentWidgetState::setSettingsFileOverride(
        m_settingsFolder.filePath(QStringLiteral("%1.ini").arg(QTest::currentTestFunction())));
}

void TestDocumentLayout::cleanup()
{
    DocumentWidgetState::setSettingsFileOverride(QString());
    closeDatabase(m_connectionName);
}

void TestDocumentLayout::theSpaceDropDownListsEverySpaceAndSelectsOne()
{
    // §2.3: company spaces then vessel spaces, as a drop-down rather than a
    // list taking a third of the column.
    Stack s(database(), officeContext());

    QString manual;
    QString circulars;
    QVERIFY(s.spaces.createCompanySpace(QStringLiteral("SMS Manual"), SpaceKind::Manual,
                                        QString(), &manual));
    QVERIFY(s.spaces.createCompanySpace(QStringLiteral("Circulars"), SpaceKind::Collection,
                                        QString(), &circulars));

    DocumentSpacePanel panel(s.spaces, s.pageRemovals);
    panel.reload();

    auto* drop = panel.findChild<QComboBox*>(QStringLiteral("documentSpaceSelector"));
    QVERIFY2(drop != nullptr, "the spaces are a drop-down now");
    QCOMPARE(drop->count(), 2);

    // Selecting by id still works, which is what a search result needs.
    panel.select(circulars);
    QCOMPARE(panel.selectedSpace().id, circulars);
    panel.select(manual);
    QCOMPARE(panel.selectedSpace().id, manual);

    // §2.3's [+] and [⋯] are there, and the space's own actions are behind
    // the menu rather than on three buttons.
    QVERIFY(panel.findChild<QToolButton*>(QStringLiteral("newPageQuickButton")) != nullptr);
    QVERIFY(panel.findChild<QToolButton*>(QStringLiteral("spaceMenuButton")) != nullptr);
    QVERIFY(panel.findChild<QAction*>(QStringLiteral("newSpaceButton")) != nullptr);
    QVERIFY(panel.findChild<QAction*>(QStringLiteral("renameSpaceButton")) != nullptr);
    QVERIFY(panel.findChild<QAction*>(QStringLiteral("deleteSpaceButton")) != nullptr);
}

void TestDocumentLayout::theTreeHasEveryActionTheButtonRowHad()
{
    // §2.3 lists seven: New page here, New child page, Move up, Move down,
    // Move to…, Delete / Withdraw, Undo withdraw. Asserted by name, so a
    // button that was quietly dropped on the way to a menu would show up
    // here rather than on the developer's screen.
    Stack s(database(), officeContext());

    QString spaceId;
    QVERIFY(s.spaces.createCompanySpace(QStringLiteral("SMS Manual"), SpaceKind::Manual,
                                        QString(), &spaceId));
    QString pageId;
    QVERIFY(s.pages.create(spaceId, QString(), QStringLiteral("Chapter 5"), &pageId));

    DocumentPageStatus status(s.revisions, s.attachments);
    DocumentTreePanel  tree(s.pages, s.moves, s.pageRemovals, s.revisions, s.publisher, status);

    std::optional<DocumentSpace> space;
    QVERIFY(s.spaces.findById(spaceId, &space));
    tree.setSpace(*space, /*editable=*/true);

    for (const QString& name :
         {QStringLiteral("newPageAction"), QStringLiteral("newChildPageAction"),
          QStringLiteral("movePageUpAction"), QStringLiteral("movePageDownAction"),
          QStringLiteral("movePageToAction"), QStringLiteral("deletePageAction"),
          QStringLiteral("undoWithdrawAction")}) {
        auto* action = tree.findChild<QAction*>(name);
        QVERIFY2(action != nullptr, qPrintable(name));
    }

    // And on a read-only space every one of them that writes is greyed —
    // the same answer the buttons gave (§4.3).
    tree.setSpace(*space, /*editable=*/false);
    QVERIFY(!tree.findChild<QAction*>(QStringLiteral("newPageAction"))->isEnabled());
    QVERIFY(!tree.findChild<QAction*>(QStringLiteral("deletePageAction"))->isEnabled());
    QVERIFY(!tree.findChild<QAction*>(QStringLiteral("movePageUpAction"))->isEnabled());
}

void TestDocumentLayout::theRightClickMenuMovesAPageLikeTheButtonsDid()
{
    // The actions are wired to the same work: triggering Move down from the
    // menu reorders the tree exactly as the ▼ button used to.
    Stack s(database(), officeContext());

    QString spaceId;
    QVERIFY(s.spaces.createCompanySpace(QStringLiteral("SMS Manual"), SpaceKind::Manual,
                                        QString(), &spaceId));
    QString first;
    QString second;
    QVERIFY(s.pages.create(spaceId, QString(), QStringLiteral("Chapter 5"), &first));
    QVERIFY(s.pages.create(spaceId, QString(), QStringLiteral("Chapter 6"), &second));

    DocumentPageStatus status(s.revisions, s.attachments);
    DocumentTreePanel  tree(s.pages, s.moves, s.pageRemovals, s.revisions, s.publisher, status);

    std::optional<DocumentSpace> space;
    QVERIFY(s.spaces.findById(spaceId, &space));
    tree.setSpace(*space, true);
    tree.select(first);

    auto* widget = tree.findChild<QTreeWidget*>(QStringLiteral("documentPageTree"));
    // Both pages are unpublished drafts, so each carries the • marker — the
    // order is what this is about, not the decoration.
    QVERIFY(widget->topLevelItem(0)->text(0).startsWith(QStringLiteral("Chapter 5")));

    tree.findChild<QAction*>(QStringLiteral("movePageDownAction"))->trigger();

    QVERIFY(widget->topLevelItem(0)->text(0).startsWith(QStringLiteral("Chapter 6")));
    QVERIFY(widget->topLevelItem(1)->text(0).startsWith(QStringLiteral("Chapter 5")));
    // Still selected, so the reorder did not move the reader's place.
    QCOMPARE(tree.selectedPageId(), first);
}

void TestDocumentLayout::attachmentsAreFoldedWhenThePageHasNoneAndOpenWhenItDoes()
{
    // §2.3: "▸ Attachments (2)", folded when the page has none.
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    DocumentAttachmentPanel panel(s.attachments);
    panel.showFor(page.pageId, /*editable=*/true);

    auto* fold  = panel.findChild<QToolButton*>(QStringLiteral("attachmentsFoldButton"));
    auto* table = panel.findChild<QTableWidget*>(QStringLiteral("attachmentTable"));
    QVERIFY(fold != nullptr);
    QVERIFY(table != nullptr);

    QVERIFY2(fold->text().contains(QStringLiteral("(0)")), qPrintable(fold->text()));
    QVERIFY2(!table->isVisibleTo(&panel), "folded when the page has no files");

    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Form.docx"), QString(),
                              fileOf(QStringLiteral("v1")), QString(), nullptr));
    panel.reload();

    QVERIFY2(fold->text().contains(QStringLiteral("(1)")), qPrintable(fold->text()));
    QVERIFY2(table->isVisibleTo(&panel), "unfolded once there is something in it");

    // And the heading folds it again, which is the reader's to decide.
    fold->click();
    QVERIFY(!table->isVisibleTo(&panel));

    // Every action that was a button is on the menu (§2.3).
    QVERIFY(panel.findChild<QPushButton*>(QStringLiteral("addAttachmentButton")) != nullptr);
    QVERIFY(panel.findChild<QToolButton*>(QStringLiteral("attachmentMenuButton")) != nullptr);
    for (const QString& name : {QStringLiteral("uploadAttachmentVersionButton"),
                                QStringLiteral("openAttachmentButton"),
                                QStringLiteral("saveAttachmentAsButton"),
                                QStringLiteral("attachmentVersionsButton"),
                                QStringLiteral("removeAttachmentButton")}) {
        QVERIFY2(panel.findChild<QAction*>(name) != nullptr, qPrintable(name));
    }
}

void TestDocumentLayout::theManualButtonsAreInTheToolbarAboveThePage()
{
    // §2.3: Publish revision… and Revisions… moved from under the tree to
    // the toolbar above the page, and only a Manual space has them.
    Stack s(database(), officeContext());

    QString manual;
    QVERIFY(s.spaces.createCompanySpace(QStringLiteral("SMS Manual"), SpaceKind::Manual,
                                        QString(), &manual));
    QString pageId;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Chapter 5"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("Chapter 5"),
                              paragraph(QStringLiteral("Text"))));
    QVERIFY(s.publisher.publishManual(manual, QStringLiteral("Initial issue"), nullptr));

    DocumentPageStatus          status(s.revisions, s.attachments);
    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    DocumentPageState state;
    QVERIFY(status.stateFor(*page, /*spaceIsManual=*/true, &state));

    std::optional<DocumentSpace> space;
    QVERIFY(s.spaces.findById(manual, &space));

    DocumentPageView view(s.images, s.attachments);
    view.showPage(state, *space, {QStringLiteral("SMS Manual")}, /*editable=*/true);

    auto* publishRevision =
        view.findChild<QPushButton*>(QStringLiteral("publishRevisionButton"));
    auto* revisions = view.findChild<QPushButton*>(QStringLiteral("recordOfRevisionsButton"));
    auto* publishPage = view.findChild<QPushButton*>(QStringLiteral("publishPageButton"));
    QVERIFY(publishRevision != nullptr);
    QVERIFY(revisions != nullptr);

    QVERIFY(publishRevision->isVisibleTo(&view));
    QVERIFY(revisions->isVisibleTo(&view));
    QVERIFY2(!publishPage->isVisibleTo(&view),
             "a manual's page has no Publish of its own (§6.2)");

    // Both report outwards rather than acting: publishing a manual covers
    // every page of the space, so it stays the tree's to carry out.
    QSignalSpy publishAsked(&view, &DocumentPageView::publishRevisionRequested);
    QSignalSpy revisionsAsked(&view, &DocumentPageView::revisionsRequested);
    publishRevision->click();
    revisions->click();
    QCOMPARE(publishAsked.size(), 1);
    QCOMPARE(revisionsAsked.size(), 1);
}

void TestDocumentLayout::aSplitterPositionAndADialogSizeComeBackAfterARestart()
{
    // §2.3 and §2.4, through a throwaway settings file: what the user
    // dragged and resized is theirs to keep.
    {
        QSplitter splitter(Qt::Horizontal);
        auto*     left  = new QWidget(&splitter);
        auto*     right = new QWidget(&splitter);
        splitter.addWidget(left);
        splitter.addWidget(right);
        splitter.resize(600, 400);
        DocumentWidgetState::remember(&splitter, QStringLiteral("test"));

        splitter.setSizes({150, 450});
        // The save is wired to splitterMoved, which setSizes() does not emit
        // — so the signal is what is exercised here, exactly as a drag does.
        emit splitter.splitterMoved(150, 1);
    }

    {
        QSplitter restored(Qt::Horizontal);
        restored.addWidget(new QWidget(&restored));
        restored.addWidget(new QWidget(&restored));
        restored.resize(600, 400);
        DocumentWidgetState::remember(&restored, QStringLiteral("test"));

        QCOMPARE(restored.sizes().size(), 2);
        QVERIFY2(restored.sizes().first() < restored.sizes().last(),
                 "the narrow side came back narrow");
    }

    // A dialog's size, the same way.
    {
        QWidget dialog;
        DocumentWidgetState::rememberSize(&dialog, QStringLiteral("testDialog"));
        dialog.resize(815, 505);
        // Closed, which is when a dialog's size is final — and the moment
        // the size is certainly written, since a resize on a window that is
        // not on screen only posts its event.
        dialog.close();
    }
    {
        QWidget again;
        DocumentWidgetState::rememberSize(&again, QStringLiteral("testDialog"));
        QCOMPARE(again.size(), QSize(815, 505));
    }

    // And with nothing saved, a dialog opens at a share of its window rather
    // than at Qt's own small default (§2.4).
    {
        QWidget window;
        window.resize(1200, 800);
        QWidget fresh(&window);
        DocumentWidgetState::rememberSize(&fresh, QStringLiteral("neverSaved"));
        QVERIFY2(fresh.width() > 700, qPrintable(QString::number(fresh.width())));
        QVERIFY(fresh.width() < 1200);
    }
}

QTEST_MAIN(TestDocumentLayout)
#include "tst_DocumentLayout.moc"
