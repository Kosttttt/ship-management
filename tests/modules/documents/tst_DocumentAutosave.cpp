#include "DocumentAttachmentTestSupport.h"

#include "modules/documents/service/DocumentAutosave.h"
#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/ui/DocumentPageEditor.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QApplication>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **The change that was lost, and the autosave that keeps it**
// (documents-editor-redesign-spec.md §2, §9.2).
//
// What the developer reported: *"when you change something in a section and
// click another section without Save, the change is lost"*. The first case
// here is his sequence, and it was written to fail against the editor as it
// was — it did, twice over, before §2 was built:
//
//     FAIL!  : typingThenClickingAnotherSectionKeepsTheChange()
//              (leaving a section without pressing Save must keep the change)
//     FAIL!  : leavingForAnotherDocumentKeepsTheChange()
//              (leaving the page for anything else must keep the change)
//
// Every case runs the save through the same wiring the screen uses —
// `wireSaving()` is DocumentsWidget::saveDraftFor() — so a pass means the
// real screen keeps the text and not merely that a signal fired.
class TestDocumentAutosave : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §9.2, the developer's own sequence.
    void typingThenClickingAnotherSectionKeepsTheChange();
    void leavingForAnotherDocumentKeepsTheChange();

    // §2's other immediate saves.
    void closingTheWindowKeepsTheChange();
    void beingTakenOffScreenKeepsTheChange();
    void controlSSavesAtOnce();

    // §2: "the draft is written 3 seconds after the last change".
    void theDraftWritesItselfAfterTheIdleTime();
    void aBurstOfTypingWritesOnceAtTheEnd();

    // §2: no edit mode.
    void anEditablePageOpensStraightInTheEditor();
    void aReadOnlyPageOpensInTheReadingView();
    void openingAPageIsNotAChange();

    // §2's status sentence.
    void theStatusSaysSavedWithTheTime();

    // documents-editor-fixes-spec.md §2.8: the status describes the draft.
    // Publishing takes the draft away, so "Draft · saved 12:46" went on
    // standing under a page that no longer had one.
    void publishingClearsTheDraftStatus();

    // §2: "If a save fails ... leaving the page then asks."
    void aFailedSaveKeepsTheTextAndAsksBeforeLeaving();
    void keepEditingAsksTheScreenForThatPageBack();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    bool aManualOfTwoSections(Stack& s, QString* manualId, QString* firstPageId,
                              QString* secondPageId);
    bool stateOf(Stack& s, const QString& pageId, DocumentPageState* state);
    bool documentOf(Stack& s, const QString& id, DocumentSpace* space);

    // What the draft in the database holds, which is the only thing that
    // counts: it is what the page shows when it is opened again.
    QString storedDraftContent(Stack& s, const QString& pageId);
    QString storedDraftTitle(Stack& s, const QString& pageId);

    // Exactly DocumentsWidget::saveDraftFor(): the view hands over the page
    // its text belongs to, the repository writes it, and the view is told the
    // outcome.
    static void wireSaving(DocumentPageView* view, Stack* s);

    // The same, but every write fails — for §2's failure path.
    static void wireFailingSaves(DocumentPageView* view, const QString& reason);

    // Types into the editor of a view that is open for writing.
    static void typeInto(DocumentPageView* view, const QString& text);

    static void answerNextDialog(const QString& buttonText, bool* appeared);

    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentAutosave::init()
{
    m_connectionName = QStringLiteral("autosave_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
    QVERIFY(m_settingsFolder.isValid());
}

void TestDocumentAutosave::cleanup()
{
    closeDatabase(m_connectionName);
}

bool TestDocumentAutosave::aManualOfTwoSections(Stack& s, QString* manualId,
                                                QString* firstPageId, QString* secondPageId)
{
    if (!addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, manualId)) {
        return false;
    }
    if (!s.pages.create(*manualId, QString(), QStringLiteral("General"), firstPageId)) {
        return false;
    }
    if (!s.pages.create(*manualId, QString(), QStringLiteral("Mooring"), secondPageId)) {
        return false;
    }
    if (!s.pages.saveDraft(*firstPageId, QStringLiteral("General"),
                           paragraph(QStringLiteral("The published words of section one.")))) {
        return false;
    }
    if (!s.pages.saveDraft(*secondPageId, QStringLiteral("Mooring"),
                           paragraph(QStringLiteral("The published words of section two.")))) {
        return false;
    }
    return s.publisher.publishManual(*manualId, QStringLiteral("Initial issue"), anyControl(s));
}

bool TestDocumentAutosave::stateOf(Stack& s, const QString& pageId, DocumentPageState* state)
{
    DocumentPageStatus          status(s.revisions, s.attachments, s.snapshotRows);
    std::optional<DocumentPage> page;
    if (!s.pages.findById(pageId, &page) || !page.has_value()) {
        return false;
    }
    return status.stateFor(*page, /*spaceIsManual=*/true, state);
}

bool TestDocumentAutosave::documentOf(Stack& s, const QString& id, DocumentSpace* space)
{
    std::optional<DocumentSpace> found;
    if (!s.spaces.findById(id, &found) || !found.has_value()) {
        return false;
    }
    *space = *found;
    return true;
}

QString TestDocumentAutosave::storedDraftContent(Stack& s, const QString& pageId)
{
    std::optional<DocumentPage> page;
    if (!s.pages.findById(pageId, &page) || !page.has_value()) {
        return QString();
    }
    return page->draftContent;
}

QString TestDocumentAutosave::storedDraftTitle(Stack& s, const QString& pageId)
{
    std::optional<DocumentPage> page;
    if (!s.pages.findById(pageId, &page) || !page.has_value()) {
        return QString();
    }
    return page->draftTitle;
}

void TestDocumentAutosave::wireSaving(DocumentPageView* view, Stack* s)
{
    QObject::connect(view, &DocumentPageView::draftSaveRequested, view,
                     [view, s](const QString& pageId, const QString& title,
                               const QString& content) {
                         if (s->pages.saveDraft(pageId, title, content)) {
                             view->noteSaveSucceeded();
                         } else {
                             view->noteSaveFailed(s->pages.errorString());
                         }
                     });
}

void TestDocumentAutosave::wireFailingSaves(DocumentPageView* view, const QString& reason)
{
    QObject::connect(view, &DocumentPageView::draftSaveRequested, view,
                     [view, reason](const QString&, const QString&, const QString&) {
                         view->noteSaveFailed(reason);
                     });
}

void TestDocumentAutosave::typeInto(DocumentPageView* view, const QString& text)
{
    auto* editor = view->findChild<DocumentRichEdit*>(QStringLiteral("documentEditor"));
    QVERIFY(editor != nullptr);
    editor->setFocus();
    QTextCursor cursor = editor->textCursor();
    cursor.movePosition(QTextCursor::End);
    editor->setTextCursor(cursor);
    QTest::keyClicks(editor, text);
}

void TestDocumentAutosave::answerNextDialog(const QString& buttonText, bool* appeared)
{
    *appeared   = false;
    auto* timer = new QTimer;
    timer->setInterval(10);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, buttonText, appeared] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (box == nullptr) {
            return;
        }
        *appeared = true;
        for (QAbstractButton* button : box->buttons()) {
            if (button->text().remove(QChar('&')) == buttonText) {
                button->click();
                timer->stop();
                timer->deleteLater();
                return;
            }
        }
        box->reject();
        timer->stop();
        timer->deleteLater();
    });
    timer->start();
}

// §9.2: "type in a section, click another section without saving, come back —
// the text is there."
void TestDocumentAutosave::typingThenClickingAnotherSectionKeepsTheChange()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    DocumentPageView view(s.images);
    wireSaving(&view, &s);

    view.showPage(first, manual, QStringLiteral("Rev 1 in force"),
                  {QStringLiteral("Deck Manual"), QStringLiteral("General")},
                  /*editable=*/true);

    // §2: it opened in the editor, with no Edit button pressed.
    QVERIFY(view.isEditing());
    typeInto(&view, QStringLiteral("A sentence the developer typed."));

    // Now click another section: the screen selects it and tells the view to
    // show it. This is the moment the text used to go.
    DocumentPageState second;
    QVERIFY(stateOf(s, secondPageId, &second));
    view.showPage(second, manual, QStringLiteral("Rev 1 in force"),
                  {QStringLiteral("Deck Manual"), QStringLiteral("Mooring")},
                  /*editable=*/true);

    QVERIFY2(storedDraftContent(s, firstPageId)
                 .contains(QStringLiteral("A sentence the developer typed.")),
             "leaving a section without pressing Save must keep the change, not lose it");

    // The save went to the section the text was typed in, not to the one now
    // selected — which is why the page id travels with the save.
    QVERIFY2(!storedDraftContent(s, secondPageId)
                  .contains(QStringLiteral("A sentence the developer typed.")),
             "the save must go to the section the text was typed in");

    // Coming back shows it: §2 opens an editable page on its draft.
    DocumentPageState firstAgain;
    QVERIFY(stateOf(s, firstPageId, &firstAgain));
    view.showPage(firstAgain, manual, QStringLiteral("Rev 1 in force"),
                  {QStringLiteral("Deck Manual"), QStringLiteral("General")},
                  /*editable=*/true);
    QVERIFY2(view.draftContent().contains(QStringLiteral("A sentence the developer typed.")),
             "coming back to the section must show the typed text");
}

void TestDocumentAutosave::leavingForAnotherDocumentKeepsTheChange()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    DocumentPageView view(s.images);
    wireSaving(&view, &s);
    view.showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);
    typeInto(&view, QStringLiteral("Typed before leaving."));

    // Nothing selected at all, which is what choosing a folder does.
    view.showNothing(QStringLiteral("Choose a document on the left."));

    QVERIFY2(storedDraftContent(s, firstPageId).contains(QStringLiteral("Typed before leaving.")),
             "leaving the page for anything else must keep the change");
}

// §2: "immediately on ... closing the window".
void TestDocumentAutosave::closingTheWindowKeepsTheChange()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    {
        DocumentPageView view(s.images);
        wireSaving(&view, &s);
        view.showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);
        typeInto(&view, QStringLiteral("Typed before closing."));
        // The view goes out of scope here, as it does when the window closes.
    }

    QVERIFY2(storedDraftContent(s, firstPageId).contains(QStringLiteral("Typed before closing.")),
             "closing the window must keep the change");
}

// §2: "immediately on ... switching module". Being taken off screen is what
// that comes to.
void TestDocumentAutosave::beingTakenOffScreenKeepsTheChange()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    QWidget           host;
    auto*             view = new DocumentPageView(s.images, &host);
    wireSaving(view, &s);
    view->showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);
    typeInto(view, QStringLiteral("Typed before the module changed."));

    host.show();
    view->hide(); // what a stacked widget does to the page it leaves

    QVERIFY2(storedDraftContent(s, firstPageId)
                 .contains(QStringLiteral("Typed before the module changed.")),
             "being taken off screen must keep the change");
}

// §2: "Save stays ... a small button and Ctrl+S, 'save now'."
void TestDocumentAutosave::controlSSavesAtOnce()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    DocumentPageView view(s.images);
    wireSaving(&view, &s);
    view.showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);
    typeInto(&view, QStringLiteral("Saved by hand."));

    // Not yet: the three seconds have not run out and nothing has been asked.
    QVERIFY(!storedDraftContent(s, firstPageId).contains(QStringLiteral("Saved by hand.")));

    auto* editor = view.findChild<DocumentRichEdit*>(QStringLiteral("documentEditor"));
    QVERIFY(editor != nullptr);
    QTest::keyClick(editor, Qt::Key_S, Qt::ControlModifier);

    QVERIFY(storedDraftContent(s, firstPageId).contains(QStringLiteral("Saved by hand.")));

    // And the Save button reaches the same place.
    auto* save = view.findChild<QPushButton*>(QStringLiteral("savePageButton"));
    QVERIFY(save != nullptr);
    QVERIFY(save->isVisibleTo(&view));
    typeInto(&view, QStringLiteral(" And again."));
    save->click();
    QVERIFY(storedDraftContent(s, firstPageId).contains(QStringLiteral("And again.")));
}

// §2: "the draft is written 3 seconds after the last change". The interval is
// turned down so the suite does not take three seconds a case; what is under
// test is that the timer writes, not how long Qt can count for.
void TestDocumentAutosave::theDraftWritesItselfAfterTheIdleTime()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    DocumentPageView view(s.images);
    wireSaving(&view, &s);
    view.autosave()->setIdleInterval(20);
    view.showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);

    typeInto(&view, QStringLiteral("Left alone for a moment."));
    QVERIFY(view.hasPendingSave());
    QVERIFY(!storedDraftContent(s, firstPageId).contains(QStringLiteral("Left alone")));

    QTRY_VERIFY(storedDraftContent(s, firstPageId).contains(QStringLiteral("Left alone")));
    QVERIFY(!view.hasPendingSave());

    // The default is the three seconds the spec asks for, not the 20 ms this
    // case turned it down to.
    QCOMPARE(DocumentAutosave::kIdleMilliseconds, 3000);
}

// The timer restarts on every keystroke, so typing a sentence writes once at
// the end of it rather than once per letter.
void TestDocumentAutosave::aBurstOfTypingWritesOnceAtTheEnd()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    DocumentPageView view(s.images);
    wireSaving(&view, &s);
    view.autosave()->setIdleInterval(50);
    view.showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);

    QSignalSpy saves(&view, &DocumentPageView::draftSaveRequested);
    for (int i = 0; i < 8; ++i) {
        typeInto(&view, QStringLiteral("x"));
        QTest::qWait(10); // each keystroke well inside the idle time
    }
    QCOMPARE(saves.count(), 0);

    QTRY_COMPARE(saves.count(), 1);
}

// §2: "A page you may edit opens directly in the editor ... There is no Edit
// button and no separate edit screen."
void TestDocumentAutosave::anEditablePageOpensStraightInTheEditor()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    DocumentPageView view(s.images);
    view.showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);

    QVERIFY(view.isEditing());
    QVERIFY2(view.findChild<QPushButton*>(QStringLiteral("editPageButton")) == nullptr,
             "there is no Edit button any more");
    QVERIFY2(view.findChild<QPushButton*>(QStringLiteral("cancelEditButton")) == nullptr,
             "there is nothing to cancel any more");

    // It opened on the published words, which is what there is to edit.
    QVERIFY(view.draftContent().contains(QStringLiteral("published words of section one")));
}

// §2: "A page you may not edit ... opens in the reading view."
void TestDocumentAutosave::aReadOnlyPageOpensInTheReadingView()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    DocumentPageView view(s.images);
    wireSaving(&view, &s);
    view.showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/false);

    QVERIFY(!view.isEditing());

    // Nothing to save, so no Save button to press.
    auto* save = view.findChild<QPushButton*>(QStringLiteral("savePageButton"));
    QVERIFY(save != nullptr);
    QVERIFY(!save->isVisibleTo(&view));

    // And the title cannot be typed into.
    auto* title = view.findChild<QLineEdit*>(QStringLiteral("pageTitleEdit"));
    QVERIFY(title != nullptr);
    QVERIFY(title->isReadOnly());
}

// Opening a page is not editing it: setHtml() fires the editor's own
// textChanged, and counting that as a change would start the clock on every
// page anybody looked at — and write a draft for a page nobody touched.
void TestDocumentAutosave::openingAPageIsNotAChange()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    DocumentPageView view(s.images);
    wireSaving(&view, &s);
    QSignalSpy saves(&view, &DocumentPageView::draftSaveRequested);

    view.showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);
    QVERIFY(!view.hasPendingSave());
    QCOMPARE(view.statusText(), QString());

    view.flushPendingSave();
    QCOMPARE(saves.count(), 0);
}

// §2: "Status beside the title: Draft · saving… → Draft · saved 10:42."
void TestDocumentAutosave::theStatusSaysSavedWithTheTime()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    DocumentPageView view(s.images);
    wireSaving(&view, &s);
    view.showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);

    typeInto(&view, QStringLiteral("Something."));
    view.flushPendingSave();

    const QString expected =
        QStringLiteral("Draft · saved %1").arg(QTime::currentTime().toString(QStringLiteral("HH:mm")));
    QCOMPARE(view.statusText(), expected);
}

void TestDocumentAutosave::publishingClearsTheDraftStatus()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    DocumentPageView view(s.images);
    wireSaving(&view, &s);
    view.showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);

    typeInto(&view, QStringLiteral("Something."));
    view.flushPendingSave();
    QVERIFY(view.statusText().startsWith(QStringLiteral("Draft")));

    // Publish, exactly as the screen does it: the draft becomes a revision
    // and the page is shown again from what is now stored.
    QVERIFY2(s.publisher.publishManual(manualId, QStringLiteral("First issue."), anyControl(s)),
             qPrintable(s.publisher.errorString()));

    DocumentPageState published;
    QVERIFY(stateOf(s, firstPageId, &published));
    QVERIFY2(!published.page.hasDraft(), "the publish took the draft");
    view.showPage(published, manual, QStringLiteral("Rev 2 in force"), {}, /*editable=*/true);

    QVERIFY2(view.statusText().isEmpty(),
             qPrintable(QStringLiteral("the page has no draft, so the status says nothing — "
                                       "it said %1")
                            .arg(view.statusText())));
}

// §2: "If a save fails: red Not saved — <reason> ... leaving the page then
// asks Keep editing / Discard these changes — never loses work silently."
void TestDocumentAutosave::aFailedSaveKeepsTheTextAndAsksBeforeLeaving()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    DocumentPageView view(s.images);
    wireFailingSaves(&view, QStringLiteral("the disk is full"));
    view.showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);

    typeInto(&view, QStringLiteral("Work that cannot be written."));
    view.flushPendingSave();

    QCOMPARE(view.statusText(), QStringLiteral("Not saved — the disk is full"));
    QVERIFY(view.hasPendingSave());

    // Leaving asks, and the text is still in the editor while it does.
    bool asked = false;
    answerNextDialog(QStringLiteral("Discard these changes"), &asked);
    DocumentPageState second;
    QVERIFY(stateOf(s, secondPageId, &second));
    view.showPage(second, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);

    QVERIFY2(asked, "a failed save must ask before the work is thrown away");
}

// The other answer: the reader keeps the work, so the screen is asked to put
// that page back.
void TestDocumentAutosave::keepEditingAsksTheScreenForThatPageBack()
{
    Stack   s(database(), officeContext());
    QString manualId;
    QString firstPageId;
    QString secondPageId;
    QVERIFY(aManualOfTwoSections(s, &manualId, &firstPageId, &secondPageId));

    DocumentSpace manual;
    QVERIFY(documentOf(s, manualId, &manual));
    DocumentPageState first;
    QVERIFY(stateOf(s, firstPageId, &first));

    DocumentPageView view(s.images);
    wireFailingSaves(&view, QStringLiteral("the database is locked"));
    view.showPage(first, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);
    typeInto(&view, QStringLiteral("Work worth keeping."));
    view.flushPendingSave();

    QSignalSpy back(&view, &DocumentPageView::returnToPageRequested);

    bool asked = false;
    answerNextDialog(QStringLiteral("Keep editing"), &asked);
    DocumentPageState second;
    QVERIFY(stateOf(s, secondPageId, &second));
    view.showPage(second, manual, QStringLiteral("Rev 1 in force"), {}, /*editable=*/true);

    QVERIFY(asked);
    QCOMPARE(back.count(), 1);
    QCOMPARE(back.first().first().toString(), firstPageId);

    // The work is still on screen, and still the first section's.
    QVERIFY(view.draftContent().contains(QStringLiteral("Work worth keeping.")));
    QCOMPARE(view.editingPageId(), firstPageId);
}

QTEST_MAIN(TestDocumentAutosave)
#include "tst_DocumentAutosave.moc"
