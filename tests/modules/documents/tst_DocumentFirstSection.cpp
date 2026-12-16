#include "DocumentHistoryTestSupport.h"

#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/service/DocumentCreation.h"
#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/ui/DocumentAttachmentPanel.h"
#include "modules/documents/ui/DocumentDetailPresenter.h"
#include "modules/documents/ui/DocumentDetailView.h"
#include "modules/documents/ui/DocumentLibraryTree.h"
#include "modules/documents/ui/DocumentLibraryTreeActions.h"
#include "modules/documents/ui/DocumentPageEditor.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentWidgetState.h"

#include <QApplication>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include "modules/documents/ui/DocumentNewDialog.h"

#include <QRadioButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeWidget>
#include <QtTest>

#include <optional>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **A new Manual or Collection starts with something to write in**
// (step4-followups-spec.md §5).
//
// What the developer saw: New Manual → New section → Edit, three steps
// before typing a word. A Manual now arrives with "General" and a
// Collection with "New page", and the new section is selected and opened for
// editing with its title selected, so the first thing anybody does with it —
// type its real name over the placeholder — is one step.
class TestDocumentFirstSection : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // The rule itself, in the service layer.
    void aNewManualArrivesWithItsFirstSection();
    void aNewCollectionArrivesWithItsFirstPage();
    void aNewFileDocumentHasNoSections();
    void nothingIsLeftBehindWhenTheSectionCannotBeWritten();

    // The screen: selected, then opened.
    void theNewSectionIsSelectedAndAskedToBeOpened();
    void aNewSectionFromTheToolbarIsAlsoOpened();
    void theEditorOpensWithTheTitleSelected();

    // 3c's message, which §5 keeps.
    void aManualWhoseSectionsWereAllDeletedStillSaysSo();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // Answers the next modal QInputDialog with `text`, and reports whether
    // one ever appeared. A QTimer, because getText() runs its own event loop
    // and nothing else happens until it is answered.
    static void answerNextTextDialog(const QString& text, bool* appeared);

    // **New document… is a dialog of its own now**
    // (documents-polish-before-import-spec.md §4), not a QInputDialog with
    // a Name box. It is answered the same way — a timer that waits for the
    // modal to appear — but it has a kind to choose as well as a title.
    static void answerNextNewDocumentDialog(const QString& title, SpaceKind kind,
                                            bool* appeared);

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

    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentFirstSection::init()
{
    m_connectionName = QStringLiteral("firstsection_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));

    // Never the real settings file (CLAUDE.md §10.1).
    QVERIFY(m_settingsFolder.isValid());
    DocumentWidgetState::setSettingsFileOverride(
        m_settingsFolder.filePath(QStringLiteral("%1.ini").arg(QTest::currentTestFunction())));
}

void TestDocumentFirstSection::cleanup()
{
    DocumentWidgetState::setSettingsFileOverride(QString());
    closeDatabase(m_connectionName);
}

void TestDocumentFirstSection::answerNextNewDocumentDialog(const QString& title,
                                                           SpaceKind      kind,
                                                           bool*          appeared)
{
    *appeared   = false;
    auto* timer = new QTimer;
    timer->setInterval(10);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, title, kind, appeared] {
        auto* dialog = qobject_cast<DocumentNewDialog*>(QApplication::activeModalWidget());
        if (dialog == nullptr) {
            return;
        }
        *appeared = true;
        auto* button = dialog->findChild<QRadioButton*>(
            QStringLiteral("kind%1").arg(static_cast<int>(kind)));
        if (button != nullptr) {
            button->setChecked(true);
        }
        auto* titleBox =
            dialog->findChild<QLineEdit*>(QStringLiteral("newDocumentTitle"));
        if (titleBox != nullptr) {
            titleBox->setText(title);
        }
        dialog->accept();
        timer->stop();
        timer->deleteLater();
    });
    timer->start();
}

void TestDocumentFirstSection::answerNextTextDialog(const QString& text, bool* appeared)
{
    *appeared   = false;
    auto* timer = new QTimer;
    timer->setInterval(10);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, text, appeared] {
        auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
        if (dialog == nullptr) {
            return;
        }
        *appeared = true;
        dialog->setTextValue(text);
        dialog->accept();
        timer->stop();
        timer->deleteLater();
    });
    timer->start();
}

void TestDocumentFirstSection::aNewManualArrivesWithItsFirstSection()
{
    Stack s(database(), officeContext());

    QString manualId;
    QString pageId;
    QVERIFY(s.creation.create(QString(), QString(), QStringLiteral("Deck Manual"),
                              SpaceKind::Manual, QString(), &manualId, &pageId));
    QVERIFY(!manualId.isEmpty());
    QVERIFY2(!pageId.isEmpty(), "a Manual arrives with its first section");

    QList<DocumentPage> pages;
    QVERIFY(s.pages.listTree(manualId, &pages));
    QCOMPARE(pages.size(), 1);
    QCOMPARE(pages.first().id, pageId);
    // documents-editor-redesign-spec.md §4: "General", not "1 General" —
    // the number is computed from the section's position and drawn in front
    // of the title, so storing one would show as "1 1 General".
    QCOMPARE(pages.first().draftTitle, QStringLiteral("General"));

    // An ordinary draft section: nothing published, so it is renamed by
    // editing its title and deleted like any other.
    QVERIFY2(pages.first().parentId.isEmpty(), "at the top of the manual");
    QVERIFY(!pages.first().withdrawPending);

    DocumentPageStatus          status(s.revisions, s.attachments, s.snapshotRows);
    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    QVERIFY(page.has_value());
    DocumentPageState state;
    QVERIFY(status.stateFor(*page, /*spaceIsManual=*/true, &state));
    QVERIFY2(!state.hasPublished, "a draft, not something that has been issued");
}

void TestDocumentFirstSection::aNewCollectionArrivesWithItsFirstPage()
{
    Stack s(database(), officeContext());

    QString collectionId;
    QString pageId;
    QVERIFY(s.creation.create(QString(), QString(), QStringLiteral("Circulars 2026"),
                              SpaceKind::Collection, QString(), &collectionId, &pageId));
    QVERIFY(!pageId.isEmpty());

    QList<DocumentPage> pages;
    QVERIFY(s.pages.listTree(collectionId, &pages));
    QCOMPARE(pages.size(), 1);

    // A Collection's own word, and its own placeholder: "1 General" is a
    // manual's numbering, and a collection of circulars has none.
    QCOMPARE(pages.first().draftTitle, QStringLiteral("New page"));
}

void TestDocumentFirstSection::aNewFileDocumentHasNoSections()
{
    // §5: "File documents are unchanged (they open the upload as today)."
    Stack s(database(), officeContext());

    QString fileId;
    QString pageId;
    QVERIFY(s.creation.create(QString(), QString(), QStringLiteral("SOPEP"), SpaceKind::File,
                              QString(), &fileId, &pageId));
    QVERIFY(!fileId.isEmpty());
    QVERIFY2(pageId.isEmpty(), "a File document is the file: it holds no pages");

    QList<DocumentPage> pages;
    QVERIFY(s.pages.listTree(fileId, &pages));
    QVERIFY(pages.isEmpty());
}

void TestDocumentFirstSection::nothingIsLeftBehindWhenTheSectionCannotBeWritten()
{
    // The document and its first section land together or not at all. A
    // vessel installation may not write in the Company library, so asking it
    // to must leave the library exactly as it was.
    QSqlDatabase  db       = database();
    const QString vesselId = seedVessel(db, QStringLiteral("v1"), QStringLiteral("V UNO"),
                                        QStringLiteral("9074729"));
    QVERIFY(!vesselId.isEmpty());

    Stack vessel(database(), vesselContext(vesselId, QStringLiteral("9074729")));

    QString manualId;
    QString pageId;
    QVERIFY2(!vessel.creation.create(QString(), QString(), QStringLiteral("Company SMS"),
                                     SpaceKind::Manual, QString(), &manualId, &pageId),
             "a vessel may not write in the Company library");
    QVERIFY(!vessel.creation.errorString().isEmpty());

    QList<DocumentSpace> documents;
    QVERIFY(vessel.spaces.listIn(vesselId, &documents, /*includeArchived=*/true));
    QVERIFY2(documents.isEmpty(), "nothing half-created was left behind");
}

void TestDocumentFirstSection::theNewSectionIsSelectedAndAskedToBeOpened()
{
    // The whole way through, as the toolbar's New Manual goes: the dialog is
    // answered, the document and its section are written, the tree reloads,
    // and the section is selected and reported as ready to be typed in.
    Stack s(database(), officeContext());

    DocumentLibraryTree* tree = newTree(s);
    QSignalSpy           opened(tree, &DocumentLibraryTree::openForEditing);

    bool asked = false;
    // §4: the dialog, with Manual preselected by the menu item — the test
    // chooses it again here because that is what a reader does when they
    // arrive through New document… instead.
    answerNextNewDocumentDialog(QStringLiteral("Deck Manual"), SpaceKind::Manual, &asked);
    tree->actions()->newDocument(SpaceKind::Manual);
    QVERIFY2(asked, "New Manual opens the New document dialog");

    QCOMPARE(opened.size(), 1);
    const QString pageId = opened.first().first().toString();
    QVERIFY(!pageId.isEmpty());

    // §5: "the tree selects that section/page."
    QCOMPARE(tree->selectedNode().id, pageId);
    QVERIFY(tree->selectedNode().isPage());

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    QVERIFY(page.has_value());
    // §4: the stored title holds the words only.
    QCOMPARE(page->draftTitle, QStringLiteral("General"));

    delete tree;
}

void TestDocumentFirstSection::aNewSectionFromTheToolbarIsAlsoOpened()
{
    // §5: "the same happens for New section / New page from the toolbar and
    // the menu."
    Stack s(database(), officeContext());

    QString manualId;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manualId));
    QVERIFY(s.pages.create(manualId, QString(), QStringLiteral("1 General")));

    DocumentLibraryTree* tree = newTree(s);
    tree->select(manualId, /*isFolder=*/false);
    QSignalSpy opened(tree, &DocumentLibraryTree::openForEditing);

    bool asked = false;
    answerNextTextDialog(QStringLiteral("2 Mooring"), &asked);
    tree->actions()->newChild();
    QVERIFY(asked);

    QCOMPARE(opened.size(), 1);
    const QString pageId = opened.first().first().toString();
    QCOMPARE(tree->selectedNode().id, pageId);

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(pageId, &page));
    QVERIFY(page.has_value());
    QCOMPARE(page->draftTitle, QStringLiteral("2 Mooring"));

    delete tree;
}

void TestDocumentFirstSection::theEditorOpensWithTheTitleSelected()
{
    // §5: "it opens in edit mode with the title selected, ready to type
    // over." The screen calls this when the tree reports a brand-new
    // section; what is asserted here is what the reader then sees.
    Stack s(database(), officeContext());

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
    view.showPage(state, *space, QString(), {QStringLiteral("1 General")}, /*editable=*/true,
                  QStringLiteral("1"));

    // **This assertion was inverted by documents-editor-redesign-spec.md §2.**
    // It used to read `!view.isEditing()` — "showing a page reads it, as
    // everywhere else" — because a page opened for reading and Edit started
    // the editor. There is no edit mode any more: a page this installation
    // may change opens in the editor and saves itself, which is what stops a
    // change being lost by clicking another section (§9.2).
    QVERIFY2(view.isEditing(), "an editable page opens in the editor (§2)");

    view.startEditingWithTitleSelected();
    QVERIFY(view.isEditing());

    auto* title = view.findChild<QLineEdit*>(QStringLiteral("pageTitleEdit"));
    QVERIFY(title != nullptr);
    // §4: the box holds the words, the number is drawn beside it.
    QCOMPARE(title->text(), QStringLiteral("General"));
    QVERIFY2(title->selectedText() == QStringLiteral("General"),
             "the whole placeholder is selected, so typing replaces it");
    // focusWidget() rather than hasFocus(): a window that was never shown is
    // not active, so nothing in it "has" focus — but this is the widget the
    // typing would reach, which is the thing being asserted.
    QVERIFY2(view.focusWidget() == title, "and the keyboard is already in it");
}

void TestDocumentFirstSection::aManualWhoseSectionsWereAllDeletedStillSaysSo()
{
    // §5: "the empty-document message from 3c stays, for documents whose
    // sections were all deleted." The first section is now created with the
    // manual, so this message is no longer what a brand-new manual shows —
    // but a manual emptied by hand must still say what it is.
    Stack s(database(), officeContext());

    QString manualId;
    QString pageId;
    QVERIFY(s.creation.create(QString(), QString(), QStringLiteral("Deck Manual"),
                              SpaceKind::Manual, QString(), &manualId, &pageId));
    QVERIFY(s.pageRemovals.softDelete(pageId));

    DocumentLibraryTree*    tree = newTree(s);
    DocumentDetailView      detail(s.images);
    DocumentAttachmentPanel attachments(s.attachments);
    DocumentDetailPresenter presenter(s.spaces, s.pages, s.status, s.filePublisher,
                                      s.revisions, s.lookups, s.registerReader, tree, &detail,
                                      &attachments, nullptr);

    tree->select(manualId, /*isFolder=*/false);
    presenter.selected(tree->selectedNode());

    bool said = false;
    for (QLabel* label : detail.findChildren<QLabel*>()) {
        if (label->isVisibleTo(&detail)
            && label->text().contains(QStringLiteral("has no sections yet"))) {
            said = true;
        }
    }
    QVERIFY2(said, "a manual with nothing in it must still say so");

    delete tree;
}

QTEST_MAIN(TestDocumentFirstSection)
#include "tst_DocumentFirstSection.moc"
