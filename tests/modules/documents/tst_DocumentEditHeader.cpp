#include "DocumentAttachmentTestSupport.h"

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
#include <QVBoxLayout>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;
using namespace DocumentAttachmentTestSupport;

// **Save and Cancel at the top** (step4-followups-spec.md §4).
//
// What the developer saw: in a page's editor, Save and Cancel below the
// bottom of the screen even with the window maximised. §2 found why the
// window was too tall (the Settings column) and fixed that — but a row that
// *can* fall off the bottom is the wrong place for the only way to keep your
// work. So the two buttons moved into the header row, where Edit is, and the
// bottom row is gone.
class TestDocumentEditHeader : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void editingSwapsEditForSaveAndCancelInTheHeader();
    void thePublishingButtonsAreHiddenWhileEditing();
    void theEditorHasNoBottomSaveRow();
    void controlSSaves();
    void escapeWithTypedTextAsksFirst();
    void escapeWithNothingTypedJustLeaves();
    void saveStaysInViewOnAFullSizeWindow();

private:
    QSqlDatabase database() { return QSqlDatabase::database(m_connectionName); }

    // One published page of a Collection, which is the case with the most
    // buttons on show: Publish… belongs to a Collection page, and Edit,
    // History and Attachments to every page.
    bool aPublishedCollectionPage(Stack& s, DocumentPageState* state, DocumentSpace* space);

    // Answers the next modal message box with `which`, and reports whether
    // one ever appeared. A QTimer rather than a direct call, because the box
    // is opened with exec() and nothing else runs until it is answered.
    static void answerNextDialog(QMessageBox::StandardButton which, bool* appeared);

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

void TestDocumentEditHeader::answerNextDialog(QMessageBox::StandardButton which,
                                              bool*                       appeared)
{
    *appeared     = false;
    auto* timer   = new QTimer;
    timer->setInterval(10);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, which, appeared] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (box == nullptr) {
            return;
        }
        *appeared = true;
        if (QAbstractButton* button = box->button(which)) {
            button->click();
        } else {
            box->reject();
        }
        timer->stop();
        timer->deleteLater();
    });
    timer->start();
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

    DocumentPageStatus          status(s.revisions, s.attachments);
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

void TestDocumentEditHeader::editingSwapsEditForSaveAndCancelInTheHeader()
{
    Stack             s(database(), officeContext());
    DocumentPageState state;
    DocumentSpace     space;
    QVERIFY(aPublishedCollectionPage(s, &state, &space));

    DocumentPageView view(s.images);
    view.showPage(state, space, QStringLiteral("Rev 1"), {QStringLiteral("Circular 1")},
                  /*editable=*/true);

    auto* edit   = view.findChild<QPushButton*>(QStringLiteral("editPageButton"));
    auto* save   = view.findChild<QPushButton*>(QStringLiteral("savePageButton"));
    auto* cancel = view.findChild<QPushButton*>(QStringLiteral("cancelEditButton"));
    QVERIFY(edit != nullptr);
    QVERIFY(save != nullptr);
    QVERIFY(cancel != nullptr);

    // Reading: Edit on show, the two editing buttons not.
    QVERIFY(edit->isVisibleTo(&view));
    QVERIFY(!save->isVisibleTo(&view));
    QVERIFY(!cancel->isVisibleTo(&view));

    edit->click();
    QVERIFY(view.isEditing());

    // §4: "the header row shows Save and Cancel where Edit was."
    QVERIFY(!edit->isVisibleTo(&view));
    QVERIFY(save->isVisibleTo(&view));
    QVERIFY(cancel->isVisibleTo(&view));

    // And they are in the header, not in the editor: the editor is page 1 of
    // the view's stack, and neither button is inside it.
    auto* editor = view.findChild<DocumentPageEditor*>();
    QVERIFY(editor != nullptr);
    QVERIFY2(!editor->isAncestorOf(save), "Save must be in the header, not in the editor");
    QVERIFY2(!editor->isAncestorOf(cancel), "Cancel must be in the header, not in the editor");

    // Back again, so this is about the mode rather than about having once
    // pressed Edit.
    cancel->click();
    QVERIFY(!view.isEditing());
    QVERIFY(edit->isVisibleTo(&view));
    QVERIFY(!save->isVisibleTo(&view));
}

void TestDocumentEditHeader::thePublishingButtonsAreHiddenWhileEditing()
{
    // §4: "History, Publish… and Revisions… are hidden while editing — you
    // publish what you have saved."
    Stack             s(database(), officeContext());
    DocumentPageState state;
    DocumentSpace     space;
    QVERIFY(aPublishedCollectionPage(s, &state, &space));

    DocumentPageView view(s.images);
    view.showPage(state, space, QStringLiteral("Rev 1"), {QStringLiteral("Circular 1")},
                  /*editable=*/true);

    auto* history = view.findChild<QPushButton*>(QStringLiteral("pageHistoryButton"));
    auto* publish = view.findChild<QPushButton*>(QStringLiteral("publishPageButton"));
    QVERIFY(history != nullptr);
    QVERIFY(publish != nullptr);
    QVERIFY(history->isVisibleTo(&view));
    QVERIFY(publish->isVisibleTo(&view));

    view.findChild<QPushButton*>(QStringLiteral("editPageButton"))->click();
    QVERIFY(view.isEditing());

    QVERIFY2(!history->isVisibleTo(&view), "History is hidden while editing");
    QVERIFY2(!publish->isVisibleTo(&view), "Publish… is hidden while editing");

    // The Attachments toggle stays: attaching a form to a page is part of
    // editing it, and it is the only way back to a folded column.
    auto* attachments = view.findChild<QPushButton*>(QStringLiteral("toggleAttachmentsButton"));
    QVERIFY(attachments != nullptr);
    QVERIFY(attachments->isVisibleTo(&view));
}

void TestDocumentEditHeader::theEditorHasNoBottomSaveRow()
{
    // §4: "Remove the bottom Save / Cancel row; the editor gets that space."
    // Asked of the editor widget itself, so that putting a row back would
    // fail here even if the header buttons were also present.
    Stack s(database(), officeContext());

    DocumentPageEditor editor(s.images);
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

void TestDocumentEditHeader::controlSSaves()
{
    Stack             s(database(), officeContext());
    DocumentPageState state;
    DocumentSpace     space;
    QVERIFY(aPublishedCollectionPage(s, &state, &space));

    DocumentPageView view(s.images);
    view.showPage(state, space, QStringLiteral("Rev 1"), {QStringLiteral("Circular 1")},
                  /*editable=*/true);
    view.findChild<QPushButton*>(QStringLiteral("editPageButton"))->click();
    QVERIFY(view.isEditing());

    QSignalSpy saved(&view, &DocumentPageView::draftSaveRequested);

    // Sent to the editor, which is where the cursor is while editing. The
    // rich-text editor handles neither Ctrl+S nor Esc, so both arrive at the
    // editor page by ordinary propagation (§4).
    auto* editor = view.findChild<DocumentPageEditor*>();
    QVERIFY(editor != nullptr);
    QTest::keyClick(editor, Qt::Key_S, Qt::ControlModifier);

    QCOMPARE(saved.size(), 1);
}

void TestDocumentEditHeader::escapeWithTypedTextAsksFirst()
{
    // §4: "Esc for Cancel with the existing 'discard changes?' question if
    // anything was typed."
    Stack             s(database(), officeContext());
    DocumentPageState state;
    DocumentSpace     space;
    QVERIFY(aPublishedCollectionPage(s, &state, &space));

    DocumentPageView view(s.images);
    view.showPage(state, space, QStringLiteral("Rev 1"), {QStringLiteral("Circular 1")},
                  /*editable=*/true);
    view.findChild<QPushButton*>(QStringLiteral("editPageButton"))->click();
    QVERIFY(view.isEditing());

    // Something typed into the title, which is as much a change as the text.
    auto* title = view.findChild<QLineEdit*>(QStringLiteral("pageTitleEdit"));
    QVERIFY(title != nullptr);
    title->setText(QStringLiteral("Circular 1 — revised"));

    auto* editor = view.findChild<DocumentPageEditor*>();
    QVERIFY(editor != nullptr);

    // Answered "No": the question was asked, and nothing was thrown away.
    bool asked = false;
    answerNextDialog(QMessageBox::No, &asked);
    QTest::keyClick(editor, Qt::Key_Escape);
    QTRY_VERIFY(asked);
    QVERIFY2(view.isEditing(), "answering No leaves the edit exactly where it was");
    QCOMPARE(title->text(), QStringLiteral("Circular 1 — revised"));

    // Answered "Yes": now it leaves.
    asked = false;
    answerNextDialog(QMessageBox::Yes, &asked);
    QTest::keyClick(editor, Qt::Key_Escape);
    QTRY_VERIFY(asked);
    QTRY_VERIFY(!view.isEditing());
}

void TestDocumentEditHeader::escapeWithNothingTypedJustLeaves()
{
    // A page opened and closed again should not interrogate anybody.
    Stack             s(database(), officeContext());
    DocumentPageState state;
    DocumentSpace     space;
    QVERIFY(aPublishedCollectionPage(s, &state, &space));

    DocumentPageView view(s.images);
    view.showPage(state, space, QStringLiteral("Rev 1"), {QStringLiteral("Circular 1")},
                  /*editable=*/true);
    view.findChild<QPushButton*>(QStringLiteral("editPageButton"))->click();
    QVERIFY(view.isEditing());

    bool asked = false;
    answerNextDialog(QMessageBox::Yes, &asked);

    auto* editor = view.findChild<DocumentPageEditor*>();
    QTest::keyClick(editor, Qt::Key_Escape);

    QVERIFY2(!view.isEditing(), "nothing typed, so nothing to ask about");
    QVERIFY2(!asked, "no question should have been asked");
}

void TestDocumentEditHeader::saveStaysInViewOnAFullSizeWindow()
{
    // §7's second half of §2: "Documents editor with the window at
    // 1920 × 1040 shows Save in view." It is in the header row now, so this
    // holds by construction — which is the whole point of moving it, and
    // worth a test that would catch anybody moving it back.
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

    view.findChild<QPushButton*>(QStringLiteral("editPageButton"))->click();
    QVERIFY(view.isEditing());

    auto* save = view.findChild<QPushButton*>(QStringLiteral("savePageButton"));
    QVERIFY(save != nullptr);
    QVERIFY(save->isVisible());

    // Its rectangle in the view's own coordinates, entirely inside the view.
    const QRect inView(save->mapTo(&view, QPoint(0, 0)), save->size());
    QVERIFY2(view.rect().contains(inView),
             qPrintable(QStringLiteral("Save is at %1,%2 %3x%4 in a view of %5x%6")
                            .arg(inView.x())
                            .arg(inView.y())
                            .arg(inView.width())
                            .arg(inView.height())
                            .arg(view.width())
                            .arg(view.height())));

    // And near the top, not the bottom: §4 is about where it is, not just
    // that it is somewhere.
    QVERIFY2(inView.bottom() < view.height() / 2,
             "Save belongs in the header row, not down the page");
}

QTEST_MAIN(TestDocumentEditHeader)
#include "tst_DocumentEditHeader.moc"
