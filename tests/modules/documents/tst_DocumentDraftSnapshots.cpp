#include "DocumentAttachmentTestSupport.h"

#include "modules/documents/data/DocumentDraftSnapshotRepository.h"
#include "modules/documents/service/DocumentDraftSnapshots.h"
#include "modules/documents/ui/DocumentDraftHistoryPanel.h"
#include "modules/documents/ui/DocumentPageActions.h"
#include "modules/documents/ui/DocumentPageToolbar.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QImage>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;

// **The text that could still be lost, and the snapshots that keep it**
// (documents-polish-before-import-spec.md §1).
//
// Published text has been recoverable since step 2. Draft text was not:
// autosave writes the draft three seconds after the last change, and the
// editor's undo stack dies with the editor, so pasting the wrong thing over
// a section and clicking away destroyed the previous text with no way back.
//
// The first case here is that sequence, written to fail against the module
// as it was — and it did, before §1 was built:
//
//     FAIL!  : pastingOverADraftLeavesTheEarlierTextRecoverable()
//              'before the paste, the draft said this' returned FALSE.
//              (the earlier draft must still be recoverable)
//
// Every case goes through DocumentPageActions, which is what the screen's
// autosave calls, so a pass means the real save path keeps the text and not
// merely that the repository can store a row.
class TestDocumentDraftSnapshots : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void pastingOverADraftLeavesTheEarlierTextRecoverable();
    void oneSnapshotPerEditingSessionNotPerAutosave();
    void anEmptyDraftIsNotWorthKeeping();
    void aDraftIdenticalToTheNewestSnapshotIsNotKeptTwice();
    void onlyTheNewestFiveSurvive();
    void discardingKeepsACopyFirst();
    void publishingLeavesTheSnapshotsAlone();
    void theScreenItselfStartsAndEndsTheSession();
    void historyShowsTheEarlierDraftsAndHidesThemWhenThereAreNone();
    void restoringAnEarlierDraftKeepsTheCurrentOneFirst();
    void picturesInARestoredSnapshotStillShow();
    void theHistoryItemIsReachableOnANeverPublishedSection();

private:
    QSqlDatabase& database()
    {
        m_database = QSqlDatabase::database(m_connectionName);
        return m_database;
    }

    // The page actions as the screen builds them, so the save under test is
    // the save the application runs.
    static bool saveThrough(DocumentPageActions& actions, const QString& pageId,
                            const QString& title, const QString& content);

    // Discard draft asks first, in a modal box that would stop a test
    // dead. This arms Yes for the next one to open; one that never opens
    // fails the test rather than hanging, because the timer gives up.
    static void answerNextConfirmation(QMessageBox::StandardButton button);

    static bool stateOf(Stack& s, const QString& pageId, DocumentPageState* state);
    static bool documentOf(Stack& s, const QString& id, DocumentSpace* space);

    QSqlDatabase  m_database;
    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentDraftSnapshots::init()
{
    m_connectionName = QStringLiteral("snaps_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
    QVERIFY(m_settingsFolder.isValid());
}

void TestDocumentDraftSnapshots::cleanup()
{
    closeDatabase(m_connectionName);
}

bool TestDocumentDraftSnapshots::saveThrough(DocumentPageActions& actions,
                                             const QString&       pageId,
                                             const QString& title, const QString& content)
{
    QString error;
    const bool saved = actions.saveDraftQuietly(pageId, title, content, &error);
    if (!saved) {
        qWarning() << "the save failed:" << error;
    }
    return saved;
}

bool TestDocumentDraftSnapshots::stateOf(Stack& s, const QString& pageId,
                                         DocumentPageState* state)
{
    std::optional<DocumentPage> page;
    if (!s.pages.findById(pageId, &page) || !page.has_value()) {
        return false;
    }
    return s.status.stateFor(*page, /*spaceIsManual=*/true, state);
}

bool TestDocumentDraftSnapshots::documentOf(Stack& s, const QString& id,
                                            DocumentSpace* space)
{
    std::optional<DocumentSpace> found;
    if (!s.spaces.findById(id, &found) || !found.has_value()) {
        return false;
    }
    *space = *found;
    return true;
}

void TestDocumentDraftSnapshots::answerNextConfirmation(QMessageBox::StandardButton button)
{
    auto* timer = new QTimer;
    timer->setInterval(20);
    auto* tries = new int(0);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, tries, button] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            if (QAbstractButton* press = box->button(button)) {
                press->click();
            } else {
                box->reject();
            }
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

// **The developer's sequence.** A section with text in it, a paste over the
// whole thing, autosave, and away — and the previous text must still be
// somewhere.
void TestDocumentDraftSnapshots::pastingOverADraftLeavesTheEarlierTextRecoverable()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Safety Management Manual"), SpaceKind::Manual,
                        &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Mooring"), &section));

    DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                                nullptr);

    // The section as the reader left it yesterday.
    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("Mooring"),
                        QStringLiteral("<p>Rig the lines before the pilot boards.</p>")));
    s.snapshots.endSession(section);

    // Today: the page is opened and the whole thing is pasted over.
    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("Mooring"),
                        QStringLiteral("<p>WRONG TEXT FROM THE CLIPBOARD</p>")));
    s.snapshots.endSession(section);

    QList<DocumentDraftSnapshot> earlier;
    QVERIFY(s.snapshots.listFor(section, &earlier));
    QVERIFY2(!earlier.isEmpty(), "the earlier draft must still be recoverable");

    QVERIFY2(earlier.first().content.contains(QStringLiteral("before the pilot boards")),
             "before the paste, the draft said this");
    QCOMPARE(earlier.first().title, QStringLiteral("Mooring"));
    QCOMPARE(earlier.first().reason, DraftSnapshotReason::BeforeEditing);
}

// §1: the copy is of "the draft *as it was before* that change" — one per
// session, not one per autosave. Five copies of the last fifteen seconds of
// typing would be no use at all.
void TestDocumentDraftSnapshots::oneSnapshotPerEditingSessionNotPerAutosave()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));

    DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                                nullptr);

    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("General"),
                        QStringLiteral("<p>One.</p>")));
    s.snapshots.endSession(section);

    // One session, four autosaves, as a burst of typing produces.
    s.snapshots.startSession(section);
    for (const QString& text : {QStringLiteral("<p>Two.</p>"), QStringLiteral("<p>Three.</p>"),
                                QStringLiteral("<p>Four.</p>"), QStringLiteral("<p>Five.</p>")}) {
        QVERIFY(saveThrough(actions, section, QStringLiteral("General"), text));
    }
    s.snapshots.endSession(section);

    QList<DocumentDraftSnapshot> earlier;
    QVERIFY(s.snapshots.listFor(section, &earlier));
    QCOMPARE(earlier.size(), 1);
    QVERIFY2(earlier.first().content.contains(QStringLiteral("One.")),
             "the state the session started from, not its third keystroke");
}

// §1: "No snapshot when the draft is empty (nothing to keep)".
//
// Two ways a draft is empty, and both are here: a section straight out of
// "+ Add section", which has a title and no body, and one whose draft has
// been cleared. The first is the one that matters — every section in the
// program starts that way, and without this rule every page's oldest
// "earlier draft" would be a blank one.
void TestDocumentDraftSnapshots::anEmptyDraftIsNotWorthKeeping()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));

    // Straight out of "+ Add section": a title, no body.
    QString fresh;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Fresh"), &fresh));
    {
        DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                                    nullptr);
        s.snapshots.startSession(fresh);
        QVERIFY(saveThrough(actions, fresh, QStringLiteral("Fresh"),
                            QStringLiteral("<p>The first thing ever typed here.</p>")));

        QList<DocumentDraftSnapshot> none;
        QVERIFY(s.snapshots.listFor(fresh, &none));
        QVERIFY2(none.isEmpty(), "a title with no body is not writing to give back");
    }

    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));
    QVERIFY(s.pages.clearDraft(section));

    DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                                nullptr);

    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("General"),
                        QStringLiteral("<p>The first thing ever typed here.</p>")));

    QList<DocumentDraftSnapshot> earlier;
    QVERIFY(s.snapshots.listFor(section, &earlier));
    QVERIFY2(earlier.isEmpty(), "a copy of nothing is not something anybody would restore");
}

// §1: "or identical to the newest snapshot". Open a page, type, leave, come
// straight back and type again.
void TestDocumentDraftSnapshots::aDraftIdenticalToTheNewestSnapshotIsNotKeptTwice()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));

    DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                                nullptr);

    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("General"),
                        QStringLiteral("<p>First.</p>")));
    s.snapshots.endSession(section);

    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("General"),
                        QStringLiteral("<p>Second.</p>")));
    s.snapshots.endSession(section);

    // The third session's "before editing" copy would be "<p>Second.</p>",
    // which is not what the second session kept — so this one does count.
    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("General"),
                        QStringLiteral("<p>Third.</p>")));
    s.snapshots.endSession(section);

    // A fourth session that changes nothing: the stored draft is still
    // "<p>Third.</p>", and the newest snapshot is "<p>Second.</p>" — so this
    // one is kept. A fifth, also changing nothing, is the identical case.
    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("General"),
                        QStringLiteral("<p>Third.</p>")));
    s.snapshots.endSession(section);

    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("General"),
                        QStringLiteral("<p>Third.</p>")));
    s.snapshots.endSession(section);

    QList<DocumentDraftSnapshot> earlier;
    QVERIFY(s.snapshots.listFor(section, &earlier));

    QStringList kept;
    for (const DocumentDraftSnapshot& snapshot : earlier) {
        kept << snapshot.content;
    }
    QCOMPARE(kept, QStringList({QStringLiteral("<p>Third.</p>"),
                                QStringLiteral("<p>Second.</p>"),
                                QStringLiteral("<p>First.</p>")}));
}

// §1: "Keep the newest 5 per page; older ones are removed when a sixth is
// written."
void TestDocumentDraftSnapshots::onlyTheNewestFiveSurvive()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));

    DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                                nullptr);

    for (int round = 1; round <= 9; ++round) {
        s.snapshots.startSession(section);
        QVERIFY(saveThrough(actions, section, QStringLiteral("General"),
                            QStringLiteral("<p>Round %1.</p>").arg(round)));
        s.snapshots.endSession(section);
    }

    QList<DocumentDraftSnapshot> earlier;
    QVERIFY(s.snapshots.listFor(section, &earlier));
    QCOMPARE(earlier.size(), DocumentDraftSnapshotRepository::kKeepPerPage);

    // Newest first, and the oldest rounds are gone. Round 9 is the stored
    // draft, so the newest copy kept is round 8.
    QVERIFY2(earlier.first().content.contains(QStringLiteral("Round 8.")),
             qPrintable(earlier.first().content));
    for (const DocumentDraftSnapshot& snapshot : earlier) {
        QVERIFY2(!snapshot.content.contains(QStringLiteral("Round 1.")),
                 "the oldest must have gone");
    }
}

// §1: a copy before Discard draft, so discarding can never lose anything.
void TestDocumentDraftSnapshots::discardingKeepsACopyFirst()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &section));

    DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                                nullptr);

    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("General"),
                        QStringLiteral("<p>Half a morning's work.</p>")));
    s.snapshots.endSession(section);

    answerNextConfirmation(QMessageBox::Yes);
    QVERIFY(actions.discardDraft(section));

    QList<DocumentDraftSnapshot> earlier;
    QVERIFY(s.snapshots.listFor(section, &earlier));
    QVERIFY2(!earlier.isEmpty(), "discarding must keep a copy first");
    QCOMPARE(earlier.first().reason, DraftSnapshotReason::BeforeDiscarding);
    QVERIFY(earlier.first().content.contains(QStringLiteral("Half a morning's work.")));
}

// §1: "Publishing does **not** clear snapshots; they age out normally."
void TestDocumentDraftSnapshots::publishingLeavesTheSnapshotsAlone()
{
    Stack   s(database(), officeContext());
    QString collection;
    QVERIFY(addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &collection));
    QString page;
    QVERIFY(s.pages.create(collection, QString(), QStringLiteral("Circular 01"), &page));

    DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                                nullptr);

    s.snapshots.startSession(page);
    QVERIFY(saveThrough(actions, page, QStringLiteral("Circular 01"),
                        QStringLiteral("<p>First wording.</p>")));
    s.snapshots.endSession(page);

    s.snapshots.startSession(page);
    QVERIFY(saveThrough(actions, page, QStringLiteral("Circular 01"),
                        QStringLiteral("<p>Second wording.</p>")));
    s.snapshots.endSession(page);

    QList<DocumentDraftSnapshot> before;
    QVERIFY(s.snapshots.listFor(page, &before));
    QCOMPARE(before.size(), 1);

    QVERIFY(s.publisher.publishPage(page, QStringLiteral("First issue"), anyControl(s)));

    QList<DocumentDraftSnapshot> after;
    QVERIFY(s.snapshots.listFor(page, &after));
    QCOMPARE(after.size(), before.size());
    QCOMPARE(after.first().id, before.first().id);
}


// **The screen, end to end.** Everything above drives the service; this
// drives DocumentPageView — typing into the real editor, clicking another
// section, and coming back — because a snapshot that only the service knows
// how to take would help nobody.
//
// The two connections here are DocumentPageWiring's, copied rather than
// constructed: that class needs the tree, the presenter and the history
// actions to exist, none of which this is testing. If they ever disagree,
// the connections are five lines apart in DocumentPageWiring.cpp.
void TestDocumentDraftSnapshots::theScreenItselfStartsAndEndsTheSession()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString first;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("General"), &first));
    QString second;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Mooring"), &second));
    QVERIFY(s.pages.saveDraft(first, QStringLiteral("General"),
                              QStringLiteral("<p>The words of section one.</p>")));
    QVERIFY(s.pages.saveDraft(second, QStringLiteral("Mooring"),
                              QStringLiteral("<p>The words of section two.</p>")));
    QVERIFY(s.publisher.publishManual(manual, QStringLiteral("Initial issue"), anyControl(s)));

    // **Yesterday's unpublished work**, which is the text at risk. A
    // section with no draft at all is not: pasting over its *published*
    // words leaves them where they always were, in the revision, and
    // Discard draft puts them back. A snapshot there would keep a second
    // copy of something already kept.
    QVERIFY(s.pages.saveDraft(first, QStringLiteral("General"),
                              QStringLiteral("<p>Yesterday's unpublished work.</p>")));

    DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                                nullptr);

    DocumentSpace document;
    QVERIFY(documentOf(s, manual, &document));

    DocumentPageView view(s.images);
    QObject::connect(&view, &DocumentPageView::draftSaveRequested, &view,
                     [&](const QString& pageId, const QString& title, const QString& content) {
                         QString error;
                         if (actions.saveDraftQuietly(pageId, title, content, &error)) {
                             view.noteSaveSucceeded();
                         } else {
                             view.noteSaveFailed(error);
                         }
                     });
    QObject::connect(&view, &DocumentPageView::editingSessionChanged, &view,
                     [&](const QString& left, const QString& opened) {
                         if (!left.isEmpty()) {
                             actions.endEditingSession(left);
                         }
                         if (!opened.isEmpty()) {
                             actions.startEditingSession(opened);
                         }
                     });

    DocumentPageState state;
    QVERIFY(stateOf(s, first, &state));
    view.showPage(state, document, QStringLiteral("Rev 1 in force"),
                  {QStringLiteral("Deck Manual"), QStringLiteral("General")},
                  /*editable=*/true);
    QVERIFY(view.isEditing());

    // The paste: everything selected, then typed over.
    auto* editor = view.findChild<DocumentRichEdit*>(QStringLiteral("documentEditor"));
    QVERIFY(editor != nullptr);
    editor->setFocus();
    editor->selectAll();
    QTest::keyClicks(editor, QStringLiteral("WRONG TEXT"));

    // Click the other section. Autosave flushes on the way out.
    DocumentPageState other;
    QVERIFY(stateOf(s, second, &other));
    view.showPage(other, document, QStringLiteral("Rev 1 in force"),
                  {QStringLiteral("Deck Manual"), QStringLiteral("Mooring")},
                  /*editable=*/true);

    std::optional<DocumentPage> overwritten;
    QVERIFY(s.pages.findById(first, &overwritten));
    QVERIFY2(overwritten.has_value()
                 && overwritten->draftContent.contains(QStringLiteral("WRONG TEXT")),
             "the paste really did reach the draft");

    QList<DocumentDraftSnapshot> earlier;
    QVERIFY(s.snapshots.listFor(first, &earlier));
    QVERIFY2(!earlier.isEmpty(), "the screen must have kept the text that was pasted over");
    QVERIFY2(earlier.first().content.contains(QStringLiteral("Yesterday's unpublished work.")),
             qPrintable(earlier.first().content));
}


// §1: "In the page's **History**, a group **'Earlier drafts'** above the
// published revisions: time, reason, and the first line of text." And
// nothing at all on a page that has none, which is most pages.
void TestDocumentDraftSnapshots::historyShowsTheEarlierDraftsAndHidesThemWhenThereAreNone()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString quiet;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Untouched"), &quiet));
    QString busy;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Mooring"), &busy));

    DocumentDraftHistoryPanel panel(s.snapshots, s.pages, s.images);

    std::optional<DocumentPage> quietPage;
    QVERIFY(s.pages.findById(quiet, &quietPage) && quietPage.has_value());
    QVERIFY(panel.showFor(*quietPage, QStringLiteral("Untouched"), /*editable=*/true));
    QCOMPARE(panel.count(), 0);
    QVERIFY2(panel.isHidden() || !panel.isVisibleTo(nullptr),
             "a page with no earlier drafts must not grow an empty table");

    DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                                nullptr);
    s.snapshots.startSession(busy);
    QVERIFY(saveThrough(actions, busy, QStringLiteral("Mooring"),
                        QStringLiteral("<p>Rig the lines before the pilot boards.</p>")));
    s.snapshots.endSession(busy);
    s.snapshots.startSession(busy);
    QVERIFY(saveThrough(actions, busy, QStringLiteral("Mooring"),
                        QStringLiteral("<p>Something else entirely.</p>")));
    s.snapshots.endSession(busy);

    std::optional<DocumentPage> busyPage;
    QVERIFY(s.pages.findById(busy, &busyPage) && busyPage.has_value());
    QVERIFY(panel.showFor(*busyPage, QStringLiteral("Mooring"), /*editable=*/true));
    QCOMPARE(panel.count(), 1);

    auto* table = panel.findChild<QTableWidget*>(QStringLiteral("earlierDraftsTable"));
    QVERIFY(table != nullptr);
    QCOMPARE(table->rowCount(), 1);
    QCOMPARE(table->item(0, 1)->text(), QStringLiteral("Before editing"));
    QVERIFY2(table->item(0, 2)->text().contains(QStringLiteral("before the pilot boards")),
             qPrintable(table->item(0, 2)->text()));

    // The "Kept" column is the moment, not markup: it must read as a date
    // and a time the reader recognises.
    QVERIFY2(!table->item(0, 0)->text().isEmpty(), "the moment it was kept");
}

// §1: "**Restore** puts the snapshot's title and content into the draft —
// after snapshotting the current draft ('Before restoring'), so a restore
// can never lose anything either."
void TestDocumentDraftSnapshots::restoringAnEarlierDraftKeepsTheCurrentOneFirst()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Mooring"), &section));

    DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                                nullptr);
    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("Mooring"),
                        QStringLiteral("<p>The good text.</p>")));
    s.snapshots.endSession(section);
    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("Mooring"),
                        QStringLiteral("<p>WRONG TEXT FROM THE CLIPBOARD</p>")));
    s.snapshots.endSession(section);

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(section, &page) && page.has_value());

    DocumentDraftHistoryPanel panel(s.snapshots, s.pages, s.images);
    QVERIFY(panel.showFor(*page, QStringLiteral("Mooring"), /*editable=*/true));
    QCOMPARE(panel.count(), 1);

    auto* restore = panel.findChild<QPushButton*>(QStringLiteral("restoreDraftButton"));
    QVERIFY(restore != nullptr);
    QVERIFY2(restore->isEnabled(), "the newest copy is selected, so Restore is live");

    answerNextConfirmation(QMessageBox::Yes);
    restore->click();
    QVERIFY(panel.didRestore());

    // The good text is back in the draft.
    std::optional<DocumentPage> after;
    QVERIFY(s.pages.findById(section, &after) && after.has_value());
    QVERIFY2(after->draftContent.contains(QStringLiteral("The good text.")),
             qPrintable(after->draftContent));

    // And the wrong text — which was the draft a moment ago — is itself now
    // recoverable, marked as the copy taken before restoring.
    QList<DocumentDraftSnapshot> earlier;
    QVERIFY(s.snapshots.listFor(section, &earlier));
    QCOMPARE(earlier.first().reason, DraftSnapshotReason::BeforeRestoring);
    QVERIFY2(earlier.first().content.contains(QStringLiteral("WRONG TEXT")),
             "a restore must not be the one thing that loses text");
}

// §6's last snapshot bullet. A picture in the editor is a `doc-image:<id>`
// reference, not the bytes (documents-editor-redesign-spec.md §6), so what
// a snapshot stores is the reference. That is the right thing to store —
// five copies of a draft holding five copies of a photograph would be a
// rolling buffer measured in megabytes — but it only works while the image
// itself is still in `document_image`, which nothing in this round
// deletes. This is what holds that together: restore an earlier draft, and
// the picture it referred to still loads.
void TestDocumentDraftSnapshots::picturesInARestoredSnapshotStillShow()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Mooring"), &section));

    QImage picture(40, 30, QImage::Format_RGB32);
    picture.fill(Qt::darkBlue);
    QString imageId;
    QVERIFY2(s.images.store(picture, &imageId), qPrintable(s.images.errorString()));

    const QString withPicture =
        QStringLiteral("<p>Snap-back zones.</p><p><img src=\"doc-image:%1\"></p>")
            .arg(imageId);

    DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                               nullptr);
    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("Mooring"), withPicture));
    s.snapshots.endSession(section);

    // Pasted over, the way §1's first case does it.
    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("Mooring"),
                        QStringLiteral("<p>WRONG TEXT FROM THE CLIPBOARD</p>")));
    s.snapshots.endSession(section);

    QList<DocumentDraftSnapshot> earlier;
    QVERIFY(s.snapshots.listFor(section, &earlier));
    QCOMPARE(earlier.size(), 1);
    QVERIFY2(earlier.first().content.contains(QStringLiteral("doc-image:%1").arg(imageId)),
             "the snapshot keeps the reference, not the bytes");

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(section, &page) && page.has_value());

    DocumentDraftHistoryPanel panel(s.snapshots, s.pages, s.images);
    QVERIFY(panel.showFor(*page, QStringLiteral("Mooring"), /*editable=*/true));

    auto* restore = panel.findChild<QPushButton*>(QStringLiteral("restoreDraftButton"));
    QVERIFY(restore != nullptr);
    answerNextConfirmation(QMessageBox::Yes);
    restore->click();
    QVERIFY(panel.didRestore());

    std::optional<DocumentPage> after;
    QVERIFY(s.pages.findById(section, &after) && after.has_value());
    QVERIFY2(after->draftContent.contains(QStringLiteral("doc-image:%1").arg(imageId)),
             qPrintable(after->draftContent));

    // **And the picture still loads.** The reference is only as good as the
    // row it points at.
    const QByteArray bytes = s.images.load(imageId);
    QVERIFY2(!bytes.isEmpty(), "the image row must outlive the draft that referred to it");
    QImage loaded;
    QVERIFY(loaded.loadFromData(bytes));
    QCOMPARE(loaded.size(), QSize(40, 30));
}

// **The menu item has to be live, or none of this exists.**
//
// Found on screen, not by a test: every case above calls showHistory() or
// the panel directly, and none of them asked whether anybody could get
// there. ⋯ → History… was enabled on `state.hasPublished` alone, so on a
// never-published section it was greyed out — and that is the section
// where losing a draft hurts most, because there is no published version
// to fall back to. §1 of the round was unreachable in exactly its own
// worst case.
void TestDocumentDraftSnapshots::theHistoryItemIsReachableOnANeverPublishedSection()
{
    Stack   s(database(), officeContext());
    QString manual;
    QVERIFY(addDocument(s, QStringLiteral("Deck Manual"), SpaceKind::Manual, &manual));
    QString section;
    QVERIFY(s.pages.create(manual, QString(), QStringLiteral("Mooring"), &section));

    std::optional<DocumentSpace> space;
    QVERIFY(s.spaces.findById(manual, &space) && space.has_value());

    DocumentPageActions actions(s.pages, s.revisions, s.publisher, s.lookups, s.snapshots,
                               nullptr);

    // Written once, then pasted over in a second editing session — §1's
    // own scenario. Nothing has ever been published.
    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("Mooring"),
                        QStringLiteral("<p>Two headlines, two springs.</p>")));
    s.snapshots.endSession(section);
    s.snapshots.startSession(section);
    QVERIFY(saveThrough(actions, section, QStringLiteral("Mooring"),
                        QStringLiteral("<p>WRONG TEXT</p>")));
    s.snapshots.endSession(section);

    QList<DocumentDraftSnapshot> earlier;
    QVERIFY(s.snapshots.listFor(section, &earlier));
    QCOMPARE(earlier.size(), 1);

    std::optional<DocumentPage> page;
    QVERIFY(s.pages.findById(section, &page) && page.has_value());
    DocumentPageState state;
    QVERIFY(s.status.stateFor(*page, /*spaceIsManual=*/true, &state));
    QVERIFY2(!state.hasPublished, "nothing published — that is the whole point");

    DocumentPageToolbar toolbar;
    toolbar.showFor(state, *space, QStringLiteral("Publish Rev 0"), /*editable=*/true);

    auto* history = toolbar.findChild<QAction*>(QStringLiteral("pageHistoryAction"));
    QVERIFY(history != nullptr);
    QVERIFY2(history->isEnabled(),
             "there is an earlier draft to get back to, so History must be reachable");
}

QTEST_MAIN(TestDocumentDraftSnapshots)
#include "tst_DocumentDraftSnapshots.moc"
