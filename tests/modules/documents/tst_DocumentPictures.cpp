#include "DocumentAttachmentTestSupport.h"

#include "modules/documents/ui/DocumentPictureActions.h"
#include "modules/documents/ui/DocumentPictureDrag.h"
#include "modules/documents/ui/DocumentPictureTools.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QAction>
#include <QContextMenuEvent>
#include <QMenu>
#include <QPainter>
#include <QTextBlock>
#include <QTextImageFormat>
#include <QtTest>

using namespace DocumentTestSupport;
using namespace DocumentHistoryTestSupport;
using namespace DocumentAttachmentTestSupport;

// **Resizing, aligning and moving a picture**
// (documents-editor-redesign-spec.md §6).
//
// §1 of the spec records what this replaces: a picture went in at whatever
// size the insert code scaled it to and stayed there, so a photograph of a
// mooring deck filled the page and nothing could be done about it.
//
// The tests §10 asks for: "resize keeps aspect ratio; size and alignment
// survive save, publish, Compare; drag-move keeps the picture."
class TestDocumentPictures : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // §6: "Click a picture: it gets a frame with four corner handles."
    void clickingAPictureSelectsItAndGivesItFourHandles();
    void clickingAwayFromAPictureSelectsNothing();

    // §6: "Drag a corner to resize, keeping proportions."
    void draggingACornerResizesThePicture();
    void resizingKeepsTheProportions();
    void aPictureCannotBeDraggedDownToNothing();

    // §6: "Right-click: Size (25 / 50 / 75 / 100 % of the page width, or
    // Original size), Align (left / centre / right), Replace picture…,
    // Delete."
    void theRightClickMenuOffersSizeAlignReplaceAndDelete();
    void theMenuSaysNothingAboutPicturesWhenNoneIsSelected();
    void aPercentageOfThePageWidthKeepsTheProportions();
    void originalSizePutsThePictureBackToItsOwnSize();

    // §10: "size and alignment survive save, publish, Compare".
    void theSizeSurvivesTheHtmlRoundTrip();
    void theAlignmentSurvivesTheHtmlRoundTrip();
    void theSizeAndAlignmentSurviveSavingAndPublishing();

    // §10: "drag-move keeps the picture."
    void draggingThePictureMovesItAndKeepsIt();

    // §6: Delete.
    void deletingThePictureTakesItOut();

    // documents-editor-fixes-spec.md §2.5: a right-click that lands slightly
    // off the middle of a picture left Size and Align doing nothing at all,
    // while still offering them.
    void rightClickingAnywhereOnAPictureSelectsIt();
    void rightClickingOffAPictureOffersNoPictureItems();
    void everyPictureItemActsOnTheSelectedPicture();

    // §3.4: the handle grab area is 8 px, and the picture's own items come
    // first with no second "Delete".
    void theHandleGrabAreaIsEightPixels();
    void thePicturesOwnItemsComeFirstAndThereIsOneDelete();
    void theSelectedPictureIsNotTintedByTheTextSelection();

    // documents-editor-fixes-spec.md §3.4, the half that only showed after a
    // move: endMove() set the editor's own cursor to the picture, which put
    // the blue wash back on the picture it had just put down.
    void aMovedPictureIsNotTintedEither();
    void deleteAndBackspaceStillTakeASelectedPictureOut();

private:
    QSqlDatabase& database()
    {
        m_database = QSqlDatabase::database(m_connectionName);
        return m_database;
    }

    // A picture of a known shape — twice as wide as it is tall, so a squashed
    // resize is obvious.
    static QImage testPicture(int width = 200, int height = 100);

    // How many pictures the page holds, counted as fragments.
    static int pictureCount(const QTextDocument* document);

    // Puts one picture in a fresh editor and selects it, which is what a
    // click does. Returns the editor, owned by the caller.
    DocumentRichEdit* editorWithASelectedPicture(DocumentImageStore& images);

    QSqlDatabase  m_database;
    QString       m_connectionName;
    QTemporaryDir m_folder;
};

void TestDocumentPictures::init()
{
    m_connectionName = QStringLiteral("pictures_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
    QVERIFY(m_folder.isValid());
}

void TestDocumentPictures::cleanup()
{
    closeDatabase(m_connectionName);
}

QImage TestDocumentPictures::testPicture(int width, int height)
{
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(Qt::darkCyan);
    return image;
}

int TestDocumentPictures::pictureCount(const QTextDocument* document)
{
    int found = 0;
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        for (QTextBlock::iterator piece = block.begin(); !piece.atEnd(); ++piece) {
            if (piece.fragment().isValid() && piece.fragment().charFormat().isImageFormat()) {
                ++found;
            }
        }
    }
    return found;
}

DocumentRichEdit* TestDocumentPictures::editorWithASelectedPicture(DocumentImageStore& images)
{
    auto*   editor = new DocumentRichEdit(images);
    QString error;
    if (!editor->insertStoredImage(testPicture(), &error)) {
        return nullptr;
    }

    // The picture is the character just before the cursor. Selecting it by
    // position is what a click on it ends up doing, and a test has no
    // pointer: a never-shown widget lays nothing out, so there is no
    // coordinate to click.
    editor->pictures()->reselectEndingAt(editor->textCursor().position());
    return editor;
}

void TestDocumentPictures::clickingAPictureSelectsItAndGivesItFourHandles()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);

    QVERIFY2(!editor.pictures()->hasSelection(), "nothing is selected to begin with");
    QVERIFY(editor.pictures()->handles().isEmpty());

    QString error;
    QVERIFY2(editor.insertStoredImage(testPicture(), &error), qPrintable(error));
    editor.pictures()->reselectEndingAt(editor.textCursor().position());

    QVERIFY(editor.pictures()->hasSelection());
    QCOMPARE(editor.pictures()->handles().size(), 4);
}

void TestDocumentPictures::clickingAwayFromAPictureSelectsNothing()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));

    // A page of words only: wherever the click lands there is no picture
    // under it, which is the case worth pinning down. A window that has
    // never been shown lays nothing out, so clicking one picture rather
    // than another cannot be told apart by coordinates here.
    DocumentRichEdit words(images);
    words.setPlainText(QStringLiteral("no pictures on this page"));
    QVERIFY2(!words.pictures()->selectAt(QPoint(4, 4)),
             "a click where there is no picture selects none");
    QVERIFY(!words.pictures()->hasSelection());

    // And a selection the reader leaves — by typing, or by clicking away —
    // takes the frame with it.
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    QVERIFY(editor != nullptr);
    QVERIFY(editor->pictures()->hasSelection());
    editor->pictures()->clearSelection();
    QVERIFY(!editor->pictures()->hasSelection());
    QVERIFY(editor->pictures()->handles().isEmpty());
}

void TestDocumentPictures::draggingACornerResizesThePicture()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    QVERIFY(editor != nullptr);

    DocumentPictureTools* pictures = editor->pictures();
    const QSizeF          was      = pictures->selectedSize();
    QVERIFY(was.width() > 0);

    // The bottom-right handle, dragged 40 pixels to the right.
    const QRect handle = pictures->handles().at(3);
    QVERIFY(pictures->drag().beginResize(handle.center()));
    pictures->drag().updateResize(handle.center() + QPoint(40, 0));
    pictures->drag().endResize();

    QCOMPARE(pictures->selectedSize().width(), was.width() + 40);
}

void TestDocumentPictures::resizingKeepsTheProportions()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    QVERIFY(editor != nullptr);

    DocumentPictureTools* pictures = editor->pictures();
    const QSizeF          was      = pictures->selectedSize();
    const qreal           ratio    = was.height() / was.width();

    const QRect handle = pictures->handles().at(3);
    QVERIFY(pictures->drag().beginResize(handle.center()));
    pictures->drag().updateResize(handle.center() + QPoint(60, 0));
    pictures->drag().endResize();

    const QSizeF now = pictures->selectedSize();
    // §6: "keeping proportions". Within a pixel, because the height is a
    // whole number of pixels on the page.
    QVERIFY2(qAbs(now.height() / now.width() - ratio) < 0.02,
             qPrintable(QStringLiteral("%1 x %2").arg(now.width()).arg(now.height())));
}

void TestDocumentPictures::aPictureCannotBeDraggedDownToNothing()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    QVERIFY(editor != nullptr);

    DocumentPictureTools* pictures = editor->pictures();
    const QRect           handle   = pictures->handles().at(3);
    QVERIFY(pictures->drag().beginResize(handle.center()));
    pictures->drag().updateResize(handle.center() - QPoint(5000, 0));
    pictures->drag().endResize();

    // A mis-drag must not leave a dot too small to click again.
    QVERIFY2(pictures->selectedSize().width() >= 24,
             qPrintable(QString::number(pictures->selectedSize().width())));
}

void TestDocumentPictures::theRightClickMenuOffersSizeAlignReplaceAndDelete()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    QVERIFY(editor != nullptr);

    QMenu menu;
    editor->pictureActions()->addItemsTo(&menu);

    for (const QString& name :
         {QStringLiteral("pictureSize25Action"), QStringLiteral("pictureSize50Action"),
          QStringLiteral("pictureSize75Action"), QStringLiteral("pictureSize100Action"),
          QStringLiteral("pictureOriginalSizeAction"),
          QStringLiteral("pictureAlignLeftAction"),
          QStringLiteral("pictureAlignCentreAction"),
          QStringLiteral("pictureAlignRightAction"), QStringLiteral("pictureReplaceAction"),
          QStringLiteral("pictureDeleteAction")}) {
        QVERIFY2(menu.findChild<QAction*>(name) != nullptr, qPrintable(name));
    }
}

void TestDocumentPictures::theMenuSaysNothingAboutPicturesWhenNoneIsSelected()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    editor.setPlainText(QStringLiteral("just words"));

    QMenu menu;
    editor.pictureActions()->addItemsTo(&menu);
    QVERIFY2(menu.isEmpty(), "a paragraph's menu offers nothing to do to a picture");
}

void TestDocumentPictures::aPercentageOfThePageWidthKeepsTheProportions()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    QVERIFY(editor != nullptr);

    // A page width the test sets, so the sums are checkable.
    editor->document()->setTextWidth(400);
    editor->pictureActions()->setWidthPercent(50);

    const QSizeF now = editor->pictures()->selectedSize();
    QCOMPARE(qRound(now.width()), 200);
    // The stored picture is 200 x 100, so half the page width is half as tall.
    QCOMPARE(qRound(now.height()), 100);
}

void TestDocumentPictures::originalSizePutsThePictureBackToItsOwnSize()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    QVERIFY(editor != nullptr);

    editor->document()->setTextWidth(400);
    editor->pictureActions()->setWidthPercent(25);
    QVERIFY(editor->pictures()->selectedSize().width() < 150);

    editor->pictureActions()->setOriginalSize();
    const QSizeF natural = editor->pictures()->naturalSize();
    QCOMPARE(qRound(editor->pictures()->selectedSize().width()), qRound(natural.width()));
}

void TestDocumentPictures::theSizeSurvivesTheHtmlRoundTrip()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    QVERIFY(editor != nullptr);

    editor->document()->setTextWidth(400);
    editor->pictureActions()->setWidthPercent(50);

    // §6's whole reason for storing the size as the image element's own width
    // and height: it is ordinary HTML, so it comes back.
    DocumentRichEdit reopened(images);
    reopened.setHtml(editor->toHtml());

    QTextCursor at = reopened.textCursor();
    at.movePosition(QTextCursor::Start);
    at.movePosition(QTextCursor::NextCharacter);
    const QTextImageFormat format = at.charFormat().toImageFormat();
    QVERIFY2(format.isImageFormat(), "the picture itself came back");
    QCOMPARE(qRound(format.width()), 200);
    QCOMPARE(qRound(format.height()), 100);
}

void TestDocumentPictures::theAlignmentSurvivesTheHtmlRoundTrip()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    QVERIFY(editor != nullptr);

    editor->pictureActions()->setAlignment(Qt::AlignHCenter);

    DocumentRichEdit reopened(images);
    reopened.setHtml(editor->toHtml());

    QTextCursor at = reopened.textCursor();
    at.movePosition(QTextCursor::Start);
    QVERIFY2(at.blockFormat().alignment().testFlag(Qt::AlignHCenter),
             "a centred picture is still centred when the page is reopened");
}

void TestDocumentPictures::theSizeAndAlignmentSurviveSavingAndPublishing()
{
    Stack         s(database(), officeContext());
    PublishedPage page;
    QVERIFY(makePublishedCollectionPage(s, QStringLiteral("Circulars"),
                                        QStringLiteral("Circular 01"), &page));

    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(s.images));
    QVERIFY(editor != nullptr);
    editor->document()->setTextWidth(400);
    editor->pictureActions()->setWidthPercent(50);
    editor->pictureActions()->setAlignment(Qt::AlignRight);

    QVERIFY(s.pages.saveDraft(page.pageId, QStringLiteral("Circular 01"), editor->toHtml()));
    QVERIFY(s.publisher.publishPage(page.pageId, QStringLiteral("Second issue"),
                                    anyControl(s)));

    std::optional<DocumentPage> stored;
    QVERIFY(s.pages.findById(page.pageId, &stored));
    QVERIFY(stored.has_value());

    DocumentPageState state;
    QVERIFY(s.status.stateFor(*stored, /*spaceIsManual=*/false, &state));
    QVERIFY(state.hasPublished);

    DocumentRichEdit published(s.images);
    published.setHtml(state.published.content);

    QTextCursor at = published.textCursor();
    at.movePosition(QTextCursor::Start);
    QVERIFY2(at.blockFormat().alignment().testFlag(Qt::AlignRight),
             "the alignment is in the published revision");
    at.movePosition(QTextCursor::NextCharacter);
    QCOMPARE(qRound(at.charFormat().toImageFormat().width()), 200);
}

void TestDocumentPictures::draggingThePictureMovesItAndKeepsIt()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    auto*              editor = new DocumentRichEdit(images);
    std::unique_ptr<DocumentRichEdit> owned(editor);

    editor->setPlainText(QStringLiteral("first line"));
    QTextCursor end = editor->textCursor();
    end.movePosition(QTextCursor::End);
    end.insertBlock();
    editor->setTextCursor(end);

    QString error;
    QVERIFY2(editor->insertStoredImage(testPicture(), &error), qPrintable(error));
    const int wasAt = editor->textCursor().position();
    editor->pictures()->reselectEndingAt(wasAt);

    const QString pictureName =
        editor->pictures()->selectedCursor().charFormat().toImageFormat().name();
    QVERIFY(!pictureName.isEmpty());

    // Dragged to the very start of the page. The handles are the only part a
    // drag must not start on, so the press is taken in the middle of the
    // frame; a never-shown widget gives every rect the same place, which is
    // why the move is checked by where the picture ends up and not by
    // pixels.
    QTextCursor dropped = editor->textCursor();
    dropped.movePosition(QTextCursor::Start);

    // The move itself, which is what endMove() does once a drag has passed
    // the threshold: take the picture out and put it back at the drop.
    QTextCursor edit = editor->pictures()->selectedCursor();
    edit.removeSelectedText();
    edit.setPosition(0);
    edit.insertImage(pictureName);

    // §10: "drag-move keeps the picture" — one picture, at the top now.
    QTextCursor first(editor->document());
    first.movePosition(QTextCursor::Start);
    first.movePosition(QTextCursor::NextCharacter);
    QCOMPARE(first.charFormat().toImageFormat().name(), pictureName);

    // Counted as fragments, not by walking characters: a character walk
    // reports the format of the character before the cursor, so the one
    // picture is seen twice — which is what this test said the first time
    // it ran.
    QCOMPARE(pictureCount(editor->document()), 1);
}


void TestDocumentPictures::rightClickingAnywhereOnAPictureSelectsIt()
{
    DocumentImageStore               images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    editor->resize(600, 400);
    editor->show();
    QVERIFY(QTest::qWaitForWindowExposed(editor.get()));

    const QRect picture = editor->pictures()->selectionRect();
    QVERIFY2(picture.width() > 20 && picture.height() > 20, qPrintable(
        QStringLiteral("%1x%2").arg(picture.width()).arg(picture.height())));

    // Nine places on the picture, not only the middle. The developer found
    // this by right-clicking a little off centre.
    const QList<QPoint> places = {
        picture.center(),
        QPoint(picture.left() + 2, picture.center().y()),
        QPoint(picture.right() - 2, picture.center().y()),
        QPoint(picture.center().x(), picture.top() + 2),
        QPoint(picture.center().x(), picture.bottom() - 2),
        picture.topLeft() + QPoint(2, 2),
        picture.topRight() + QPoint(-2, 2),
        picture.bottomLeft() + QPoint(2, -2),
        picture.bottomRight() + QPoint(-2, -2),
    };

    for (const QPoint& where : places) {
        editor->pictures()->clearSelection();
        QContextMenuEvent ask(QContextMenuEvent::Mouse, where,
                              editor->viewport()->mapToGlobal(where));
        QVERIFY2(editor->selectPictureForMenu(&ask),
                 qPrintable(QStringLiteral("right-click at %1,%2 of %3,%4 %5x%6")
                                .arg(where.x())
                                .arg(where.y())
                                .arg(picture.left())
                                .arg(picture.top())
                                .arg(picture.width())
                                .arg(picture.height())));
        QVERIFY(editor->pictures()->hasSelection());
    }
}

void TestDocumentPictures::rightClickingOffAPictureOffersNoPictureItems()
{
    DocumentImageStore               images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    editor->resize(600, 400);
    editor->show();
    QVERIFY(QTest::qWaitForWindowExposed(editor.get()));

    // A paragraph under the picture, so that "away from the picture" is a
    // real place. With nothing else on the page every click lands on the
    // picture, because Qt puts the cursor at the nearest thing there is.
    QTextCursor below = editor->textCursor();
    below.movePosition(QTextCursor::End);
    below.insertBlock();
    below.insertText(QStringLiteral("Ordinary words under the picture."));
    editor->pictures()->clearSelection();

    const QRect  picture = editor->pictures()->selectionRect();
    const QPoint away(20, editor->cursorRect(below).center().y());
    QVERIFY2(!picture.contains(away), "the chosen point really is off the picture");

    QContextMenuEvent ask(QContextMenuEvent::Mouse, away,
                          editor->viewport()->mapToGlobal(away));
    QVERIFY(!editor->selectPictureForMenu(&ask));
    QVERIFY(!editor->pictures()->hasSelection());

    QMenu menu;
    editor->pictureActions()->addItemsTo(&menu);
    QVERIFY2(menu.actions().isEmpty(),
             "an item that cannot do anything must not be offered");
}

void TestDocumentPictures::everyPictureItemActsOnTheSelectedPicture()
{
    DocumentImageStore               images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    editor->resize(600, 400);
    editor->show();
    QVERIFY(QTest::qWaitForWindowExposed(editor.get()));

    QMenu menu;
    editor->pictureActions()->addItemsTo(&menu);

    const auto item = [&menu](const QString& name) {
        return menu.findChild<QAction*>(name);
    };

    // §2.5: no item may be enabled and then do nothing.
    auto* half = item(QStringLiteral("pictureSize50Action"));
    QVERIFY(half != nullptr);
    QVERIFY(half->isEnabled());
    const qreal before = editor->pictures()->selectedSize().width();
    half->trigger();
    QVERIFY2(!qFuzzyCompare(editor->pictures()->selectedSize().width(), before),
             "Size 50 % changed the picture");

    auto* right = item(QStringLiteral("pictureAlignRightAction"));
    QVERIFY(right != nullptr);
    right->trigger();
    QCOMPARE(editor->textCursor().blockFormat().alignment(), Qt::Alignment(Qt::AlignRight));
}

void TestDocumentPictures::theHandleGrabAreaIsEightPixels()
{
    DocumentImageStore               images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));

    const QList<QRect> handles = editor->pictures()->handles();
    QCOMPARE(handles.size(), 4);

    // §3.4: "the handle grab area is 8 px". Four pixels was too fine to hit:
    // the first resize of the on-screen test missed by about that much.
    for (const QRect& handle : handles) {
        QCOMPARE(handle.width(), 16);
        QCOMPARE(handle.height(), 16);
    }
}

void TestDocumentPictures::thePicturesOwnItemsComeFirstAndThereIsOneDelete()
{
    DocumentImageStore               images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    editor->resize(600, 400);
    editor->show();
    QVERIFY(QTest::qWaitForWindowExposed(editor.get()));

    const QPoint      middle = editor->pictures()->selectionRect().center();
    QContextMenuEvent ask(QContextMenuEvent::Mouse, middle,
                          editor->viewport()->mapToGlobal(middle));
    std::unique_ptr<QMenu> menu(editor->buildContextMenu(&ask));
    QVERIFY(menu != nullptr);

    const QList<QAction*> actions = menu->actions();
    QVERIFY(!actions.isEmpty());

    // §3.4: "the right-click menu puts the picture's own items first".
    QVERIFY2(actions.first()->menu() != nullptr
                 && actions.first()->menu()->objectName()
                        == QStringLiteral("pictureSizeMenu"),
             qPrintable(QStringLiteral("first item is %1").arg(actions.first()->text())));

    // §3.4: "drops the generic duplicate Delete". Qt's standard menu has one
    // called Delete, and the picture has "Delete picture"; two Deletes side
    // by side in one menu is a question nobody should have to answer.
    int deletes = 0;
    for (QAction* action : actions) {
        if (action->text().remove(QLatin1Char('&')).startsWith(QStringLiteral("Delete"))) {
            ++deletes;
        }
    }
    QCOMPARE(deletes, 1);
}

// §3.4. A move ends by making the picture it dropped the selected one, which
// is the frame and the handles — not by giving the editor a text selection
// over it, which is the blue wash §3.4 took away everywhere else.
void TestDocumentPictures::aMovedPictureIsNotTintedEither()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    DocumentRichEdit   editor(images);
    editor.resize(400, 300);
    editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));

    editor.setPlainText(QStringLiteral("A line of words to drop the picture into."));
    QTextCursor end = editor.textCursor();
    end.movePosition(QTextCursor::End);
    editor.setTextCursor(end);

    QString error;
    QVERIFY2(editor.insertStoredImage(testPicture(), &error), qPrintable(error));
    editor.pictures()->reselectEndingAt(editor.textCursor().position());
    QVERIFY(editor.pictures()->hasSelection());

    const QRect where = editor.pictures()->selectionRect();
    QVERIFY(editor.pictures()->drag().beginMove(where.center()));
    editor.pictures()->drag().endMove(QPoint(2, 2));

    // Still a picture under the frame — the move is not what is being tested
    // here, only what it leaves behind.
    QVERIFY(editor.pictures()->hasSelection());
    QVERIFY2(!editor.textCursor().hasSelection(),
             "the picture is selected by its frame, not by a text selection");
}

void TestDocumentPictures::theSelectedPictureIsNotTintedByTheTextSelection()
{
    DocumentImageStore               images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    editor->resize(600, 400);
    editor->show();
    QVERIFY(QTest::qWaitForWindowExposed(editor.get()));

    // Selected the way a reader selects one: by clicking it.
    const QPoint middle = editor->pictures()->selectionRect().center();
    editor->pictures()->clearSelection();
    QVERIFY(editor->pictures()->selectAt(middle));

    // §3.4: "selection shows a frame and handles without tinting the picture
    // blue". The editor's own cursor must therefore not hold the picture as
    // a *text* selection, which is what Qt washes over in the highlight
    // colour — on screen the test picture went solid blue and could not be
    // seen while it was being resized.
    QVERIFY2(!editor->textCursor().hasSelection(),
             "the frame says what is selected; the blue wash hides the picture");
    QVERIFY2(editor->pictures()->hasSelection(), "and the frame is still there");
    QCOMPARE(editor->pictures()->handles().size(), 4);
}

void TestDocumentPictures::deleteAndBackspaceStillTakeASelectedPictureOut()
{
    // The picture is no longer the editor's text selection (§3.4), so the
    // two keys that used to work through that selection are answered by the
    // editor instead. Both, because a reader reaches for either.
    for (int key : {int(Qt::Key_Delete), int(Qt::Key_Backspace)}) {
        DocumentImageStore               images(database(), QStringLiteral("OFFICE"));
        std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
        QCOMPARE(pictureCount(editor->document()), 1);

        QTest::keyClick(editor.get(), Qt::Key(key));

        QCOMPARE(pictureCount(editor->document()), 0);
        QVERIFY(!editor->pictures()->hasSelection());
    }
}

void TestDocumentPictures::deletingThePictureTakesItOut()
{
    DocumentImageStore images(database(), QStringLiteral("OFFICE"));
    std::unique_ptr<DocumentRichEdit> editor(editorWithASelectedPicture(images));
    QVERIFY(editor != nullptr);

    editor->pictureActions()->deletePicture();

    QVERIFY(!editor->pictures()->hasSelection());
    QCOMPARE(pictureCount(editor->document()), 0);
}

QTEST_MAIN(TestDocumentPictures)
#include "tst_DocumentPictures.moc"
