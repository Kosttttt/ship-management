#include "DocumentAttachmentTestSupport.h"

#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/ui/DocumentPageEditor.h"
#include "modules/documents/ui/DocumentPageView.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QApplication>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;
using namespace DocumentAttachmentTestSupport;

// **Where the buttons are** (step4-followups-spec.md §4, as
// documents-editor-redesign-spec.md §2 leaves it).
//
// What the developer originally saw: in a page's editor, Save and Cancel
// below the bottom of the screen even with the window maximised. §4 of the
// follow-ups round moved them into the header row, where Edit was.
//
// **Four of this suite's cases were retired by the editor redesign**, because
// §2 removed the thing they tested — edit mode:
//
// * `editingSwapsEditForSaveAndCancelInTheHeader` — there is no Edit button
//   and no Cancel button. A page you may change opens in the editor.
// * `thePublishingButtonsAreHiddenWhileEditing` — "while editing" is now the
//   normal state of an editable page, so hiding Publish during it would hide
//   it always. Publish instead saves first, which is the same guarantee
//   ("you publish what you have saved") by a better route.
// * `escapeWithTypedTextAsksFirst` and `escapeWithNothingTypedJustLeaves` —
//   Esc no longer cancels, because there is nothing to cancel: the draft
//   saves itself. What replaces the question is §2's "never loses work
//   silently", tested in tst_DocumentAutosave.
//
// What survives is what was actually worth keeping: the editor has no buttons
// of its own, and Save is somewhere it cannot fall off the bottom of.
class TestDocumentEditHeader : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theEditorHasNoBottomSaveRow();
    void saveIsInTheHeaderAndNotInTheEditor();
    void saveStaysInViewOnAFullSizeWindow();
    void controlSAsksForASave();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // One published Collection page, which is the case with the most buttons
    // on show.
    bool aPublishedCollectionPage(Stack& s, DocumentPageState* state, DocumentSpace* space);

    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentEditHeader::init()
{
    m_connectionName = QStringLiteral("edithdr_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
    QVERIFY(m_settingsFolder.isValid());
}

void TestDocumentEditHeader::cleanup()
{
    closeDatabase(m_connectionName);
}

bool TestDocumentEditHeader::aPublishedCollectionPage(Stack& s, DocumentPageState* state,
                                                      DocumentSpace* space)
{
    QString collection;
    if (!addDocument(s, QStringLiteral("Circulars"), SpaceKind::Collection, &collection)) {
        return false;
    }
    QString pageId;
    if (!s.pages.create(collection, QString(), QStringLiteral("Circular 1"), &pageId)) {
        return false;
    }
    if (!s.pages.saveDraft(pageId, QStringLiteral("Circular 1"),
                           paragraph(QStringLiteral("Original text")))) {
        return false;
    }
    if (!s.publisher.publishPage(pageId, QStringLiteral("Initial issue"), anyControl(s))) {
        return false;
    }

    DocumentPageStatus          status(s.revisions, s.attachments, s.snapshotRows);
    std::optional<DocumentPage> page;
    if (!s.pages.findById(pageId, &page) || !page.has_value()) {
        return false;
    }
    if (!status.stateFor(*page, /*spaceIsManual=*/false, state)) {
        return false;
    }

    std::optional<DocumentSpace> found;
    if (!s.spaces.findById(collection, &found) || !found.has_value()) {
        return false;
    }
    *space = *found;
    return true;
}

void TestDocumentEditHeader::theEditorHasNoBottomSaveRow()
{
    // §4: "Remove the bottom Save / Cancel row; the editor gets that space."
    // Asked of the editor widget itself, so that putting a row back would
    // fail here even if the header buttons were also present.
    Stack s(database(), officeContext());

    DocumentPageEditor        editor(s.images);
    const QList<QPushButton*> buttons = editor.findChildren<QPushButton*>();

    QStringList named;
    for (QPushButton* button : buttons) {
        // The formatting toolbar is QToolButtons, not QPushButtons, so
        // anything found here is a button somebody added back.
        named.append(button->objectName().isEmpty() ? button->text() : button->objectName());
    }
    QVERIFY2(named.isEmpty(),
             qPrintable(QStringLiteral("the editor should have no buttons of its own; found: %1")
                            .arg(named.join(QStringLiteral(", ")))));
}

void TestDocumentEditHeader::saveIsInTheHeaderAndNotInTheEditor()
{
    Stack             s(database(), officeContext());
    DocumentPageState state;
    DocumentSpace     space;
    QVERIFY(aPublishedCollectionPage(s, &state, &space));

    DocumentPageView view(s.images);
    view.showPage(state, space, QStringLiteral("Rev 1"), {QStringLiteral("Circular 1")},
                  /*editable=*/true);

    auto* save = view.findChild<QPushButton*>(QStringLiteral("savePageButton"));
    QVERIFY(save != nullptr);
    QVERIFY(save->isVisibleTo(&view));

    // Above the page, not inside the scrolling editor — which is the whole
    // reason it moved.
    auto* editor = view.findChild<DocumentPageEditor*>();
    QVERIFY(editor != nullptr);
    QVERIFY2(!editor->isAncestorOf(save), "Save must be in the header, not in the editor");

    // §2 removed the other two.
    QVERIFY(view.findChild<QPushButton*>(QStringLiteral("editPageButton")) == nullptr);
    QVERIFY(view.findChild<QPushButton*>(QStringLiteral("cancelEditButton")) == nullptr);
}

void TestDocumentEditHeader::saveStaysInViewOnAFullSizeWindow()
{
    // §7's second half of §2: "Documents editor with the window at
    // 1920 × 1040 shows Save in view." It is in the header row now, so this
    // holds by construction — which is the point of moving it, and worth a
    // test that would catch anybody moving it back.
    Stack             s(database(), officeContext());
    DocumentPageState state;
    DocumentSpace     space;
    QVERIFY(aPublishedCollectionPage(s, &state, &space));

    DocumentPageView view(s.images);
    view.resize(1920, 1040);
    view.showPage(state, space, QStringLiteral("Rev 1"), {QStringLiteral("Circular 1")},
                  /*editable=*/true);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    auto* save = view.findChild<QPushButton*>(QStringLiteral("savePageButton"));
    QVERIFY(save != nullptr);

    const QRect inView(QPoint(0, 0), view.size());
    const QRect where(save->mapTo(&view, QPoint(0, 0)), save->size());
    QVERIFY2(inView.contains(where),
             qPrintable(QStringLiteral("Save at %1,%2 %3x%4 is outside a %5x%6 window")
                            .arg(where.x())
                            .arg(where.y())
                            .arg(where.width())
                            .arg(where.height())
                            .arg(view.width())
                            .arg(view.height())));
}

void TestDocumentEditHeader::controlSAsksForASave()
{
    Stack             s(database(), officeContext());
    DocumentPageState state;
    DocumentSpace     space;
    QVERIFY(aPublishedCollectionPage(s, &state, &space));

    DocumentPageView view(s.images);
    view.showPage(state, space, QStringLiteral("Rev 1"), {QStringLiteral("Circular 1")},
                  /*editable=*/true);
    QVERIFY(view.isEditing());

    // Something to save: Ctrl+S on an untouched page writes nothing, which is
    // §2's own rule and is tested in tst_DocumentAutosave.
    auto* rich = view.findChild<DocumentRichEdit*>(QStringLiteral("documentEditor"));
    QVERIFY(rich != nullptr);
    rich->setFocus();
    QTest::keyClicks(rich, QStringLiteral("More words."));

    QSignalSpy saved(&view, &DocumentPageView::draftSaveRequested);

    // Sent to the editor page, which is where the cursor is. The rich-text
    // editor does not handle Ctrl+S, so it arrives by ordinary propagation —
    // which works in a test with no window on screen, where a button's
    // shortcut would not.
    auto* editor = view.findChild<DocumentPageEditor*>();
    QVERIFY(editor != nullptr);
    QTest::keyClick(editor, Qt::Key_S, Qt::ControlModifier);

    QCOMPARE(saved.size(), 1);
}

QTEST_MAIN(TestDocumentEditHeader)
#include "tst_DocumentEditHeader.moc"
