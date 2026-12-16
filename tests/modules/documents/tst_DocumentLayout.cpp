#include "DocumentAttachmentTestSupport.h"

#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentHistoryDialog.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentTreeMenu.h"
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

    void thePageMenuHasEveryActionTheButtonRowHad();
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

void TestDocumentLayout::thePageMenuHasEveryActionTheButtonRowHad()
{
    // §2.3 lists seven: New page here, New child page, Move up, Move down,
    // Move to…, Delete / Withdraw, Undo withdraw. Asserted by name, so a
    // button that was quietly dropped on the way to a menu would show up
    // here rather than on the developer's screen.
    //
    // **What changed with the library** (document-library-spec.md §5): the
    // menu is built and connected by DocumentLibraryTreeMenus for the length
    // of one popup, so there is no longer a panel holding wired-up actions to
    // trigger from a test. The menu itself is asked instead — which is where
    // "what is offered and what is greyed" was decided all along. That the
    // items do the work is covered where the work is: tst_DocumentTree for
    // moving and deleting pages.
    QWidget          host;
    DocumentTreeMenu menu(&host);

    menu.update(/*hasSpace=*/true, /*hasPage=*/true, /*editable=*/true,
                /*withdrawing=*/false);

    for (const QString& name :
         {QStringLiteral("newPageAction"), QStringLiteral("newChildPageAction"),
          QStringLiteral("movePageUpAction"), QStringLiteral("movePageDownAction"),
          QStringLiteral("movePageToAction"), QStringLiteral("deletePageAction")}) {
        auto* action = host.findChild<QAction*>(name);
        QVERIFY2(action != nullptr, qPrintable(name));
        QVERIFY2(action->isEnabled(), qPrintable(name));
    }

    // Undo withdraw is the seventh, and is worth offering only while
    // something is waiting to be withdrawn (§2.3).
    auto* undo = host.findChild<QAction*>(QStringLiteral("undoWithdrawAction"));
    QVERIFY(undo != nullptr);
    QVERIFY(!undo->isEnabled());
    menu.update(/*hasSpace=*/true, /*hasPage=*/true, /*editable=*/true,
                /*withdrawing=*/true);
    QVERIFY(undo->isEnabled());

    // And on a read-only library every one of them that writes is greyed —
    // the same answer the buttons gave (§4).
    menu.update(/*hasSpace=*/true, /*hasPage=*/true, /*editable=*/false,
                /*withdrawing=*/false);
    QVERIFY(!host.findChild<QAction*>(QStringLiteral("newPageAction"))->isEnabled());
    QVERIFY(!host.findChild<QAction*>(QStringLiteral("deletePageAction"))->isEnabled());
    QVERIFY(!host.findChild<QAction*>(QStringLiteral("movePageUpAction"))->isEnabled());
}

void TestDocumentLayout::attachmentsAreFoldedWhenThePageHasNoneAndOpenWhenItDoes()
{
    // §2.3: "▸ Attachments (2)", with the count on the heading.
    //
    // **Changed by documents-editor-redesign-spec.md §1**, which moved
    // attachments out of the page header into the right column "with a
    // visible + Attach file button — the developer could not find attaching".
    // Folded-when-empty hid that button on exactly the pages that have
    // nothing attached yet, which is every page somebody is about to attach
    // something to. So the section now opens whether or not there are files,
    // and the two assertions that said otherwise are inverted below.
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
    QVERIFY2(table->isVisibleTo(&panel),
             "§1: open even with no files, so + Attach file can be seen");

    QVERIFY(s.attachments.add(page.pageId, QStringLiteral("Form.docx"), QString(),
                              fileOf(QStringLiteral("v1")), QString(), nullptr));
    panel.reload();

    QVERIFY2(fold->text().contains(QStringLiteral("(1)")), qPrintable(fold->text()));
    QVERIFY2(table->isVisibleTo(&panel), "and still open once there is something in it");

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
    QVERIFY(addDocument(s, QStringLiteral("SMS Manual"), SpaceKind::Manual, &manual));
    QString pageId;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Chapter 5"), &pageId));
    QVERIFY(s.pages.saveDraft(pageId, QStringLiteral("Chapter 5"),
                              paragraph(QStringLiteral("Text"))));
    QVERIFY(s.publisher.publishManual(manual, QStringLiteral("Initial issue"), anyControl(s), nullptr));

    DocumentPageStatus          status(s.revisions, s.attachments, s.snapshotRows);
    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    DocumentPageState state;
    QVERIFY(status.stateFor(*page, /*spaceIsManual=*/true, &state));

    std::optional<DocumentSpace> space;
    QVERIFY(s.spaces.findById(manual, &space));

    // §5 of document-library-spec.md took the Attachments list out of this
    // widget and gave it a column of its own, so it no longer takes an
    // attachments repository.
    DocumentPageView view(s.images);
    view.showPage(state, *space, QStringLiteral("Rev 1"), {QStringLiteral("SMS Manual")},
                  /*editable=*/true);

    // **These assertions were rewritten by documents-editor-redesign-spec.md
    // §2.** They looked for two buttons of their own — publishRevisionButton
    // and recordOfRevisionsButton — in a row that also held Edit, History and
    // Publish…. §2 replaces that row with one primary "Publish Rev N" and a
    // ⋯ menu: the publishing of a manual is still reported outwards, and
    // Revisions… is still reachable, but neither is a button any more.
    // What is asserted is unchanged: both report outwards rather than acting,
    // because publishing a manual covers every page of it and stays the
    // tree's to carry out.
    auto* publish = view.findChild<QPushButton*>(QStringLiteral("publishPageButton"));
    auto* revisions = view.findChild<QAction*>(QStringLiteral("recordOfRevisionsAction"));
    QVERIFY(publish != nullptr);
    QVERIFY(revisions != nullptr);

    QVERIFY(publish->isVisibleTo(&view));
    QVERIFY2(revisions->isEnabled(), "only a Manual has a Record of Revisions");

    QSignalSpy publishAsked(&view, &DocumentPageView::publishRevisionRequested);
    QSignalSpy revisionsAsked(&view, &DocumentPageView::revisionsRequested);
    publish->click();
    revisions->trigger();
    QCOMPARE(publishAsked.size(), 1);
    QCOMPARE(revisionsAsked.size(), 1);

    // §2: the one button says which revision it will create.
    view.showPage(state, *space, QStringLiteral("Rev 1"), {QStringLiteral("SMS Manual")},
                  /*editable=*/true, QString(), QStringLiteral("Publish Rev 2"));
    QCOMPARE(publish->text(), QStringLiteral("Publish Rev 2"));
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
