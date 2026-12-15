#include "modules/documents/ui/DocumentRichEdit.h"

#include "modules/documents/ui/StoredImageDocument.h"

#include "modules/documents/data/DocumentImageStore.h"
#include "modules/documents/ui/DocumentHeadingNumbers.h"
#include "modules/documents/ui/DocumentImagePaste.h"
#include "modules/documents/ui/DocumentParagraphStyles.h"
#include "modules/documents/ui/DocumentPictureActions.h"
#include "modules/documents/ui/DocumentPictureDrag.h"
#include "modules/documents/ui/DocumentPictureTools.h"
#include "modules/documents/ui/WordPasteCleaner.h"

#include <QImage>
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QTextList>
#include <QUrl>

DocumentRichEdit::~DocumentRichEdit() = default;

const char* DocumentRichEdit::imageScheme()
{
    return StoredImageDocument::scheme();
}

DocumentRichEdit::DocumentRichEdit(DocumentImageStore& images, QWidget* parent)
    : QTextEdit(parent)
    , m_images(images)
{
    setAcceptRichText(true);
    // Its own document, so picture references resolve. Set before any
    // content is loaded, or the first page would draw its pictures as
    // missing and only later ones would work.
    setDocument(new StoredImageDocument(images, this));

    m_pictures       = new DocumentPictureTools(this);
    m_pictureActions = new DocumentPictureActions(*m_pictures, this);

    // §3.1. After the document is in place: it reads the headings out of
    // it and asks this widget for room.
    m_headingNumbers = new DocumentHeadingNumbers(this);

    // §4: what arrives in the editor, out of the editor itself.
    m_imagePaste = std::make_unique<DocumentImagePaste>(images);

    // **A page emptied is a page back to Normal**
    // (documents-editor-fixes-spec.md §2.6). Select all and Delete leaves
    // one paragraph behind with the format of whatever was last in it, so
    // clearing a page that ended in a heading and typing again went on
    // producing headings. Watched here rather than in a key handler because
    // a page can be emptied by Cut, by a paste that replaces everything, and
    // by Undo as well as by Delete.
    connect(document(), &QTextDocument::contentsChanged, this, [this] {
        if (!document()->isEmpty()) {
            m_hasHadText = true;
            return;
        }
        // **Only a page that had something in it and now has nothing.** A
        // page that was empty all along is a page somebody is about to
        // write: choosing Heading 1 on its first line must stand, and an
        // unconditional reset here undid it before the first word was typed.
        if (!m_hasHadText) {
            return;
        }
        m_hasHadText = false;
        DocumentParagraphStyles::normaliseEmptyDocument(this);
    });
}

bool DocumentRichEdit::insertStoredImage(const QImage& image, QString* error)
{
    const QString reference = m_imagePaste->storedReference(image, error);
    if (reference.isEmpty()) {
        return false;
    }

    QTextImageFormat format;
    format.setName(reference);
    textCursor().insertImage(format);
    return true;
}

void DocumentRichEdit::insertFromMimeData(const QMimeData* source)
{
    if (source == nullptr) {
        return;
    }

    if (source->hasHtml()) {
        // §6.1: the structure survives and Word's fonts, sizes and colours
        // do not. Pictures are pulled into the database first, so the
        // cleaner sees references it can keep rather than megabytes of
        // base64 it would carry around.
        const QString imported = m_imagePaste->importDataUriImages(source->html());
        insertHtml(WordPasteCleaner::clean(imported));
        return;
    }

    if (source->hasImage()) {
        // A screenshot or a picture copied from another program. Stored like
        // an inserted one, so there is only ever one kind of picture here.
        const QImage image = qvariant_cast<QImage>(source->imageData());
        QString      error;
        if (!image.isNull() && insertStoredImage(image, &error)) {
            return;
        }
    }

    // Plain text, or something nothing above could use: QTextEdit's own
    // handling, which inserts the text and nothing else.
    QTextEdit::insertFromMimeData(source);
}

// §3: "Tab / Shift+Tab in a list". Outside a list both keys fall through to
// QTextEdit, where Tab moves between cells of a table and inserts a tab
// elsewhere — both of which are what a reader expects there.
void DocumentRichEdit::keyPressEvent(QKeyEvent* event)
{
    // **Delete and Backspace take the selected picture out**
    // (documents-editor-fixes-spec.md §3.4). The editor's own cursor no
    // longer holds the picture as a text selection — that is what tinted it
    // blue — so the two keys are answered here against the picture tools'
    // own selection, which is what the frame on screen is drawn from.
    if (m_pictures->hasSelection()
        && (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace)) {
        m_pictureActions->deletePicture();
        event->accept();
        return;
    }

    // Any other key ends the selection: the frame would otherwise be left
    // drawn around something the cursor is no longer on.
    m_pictures->clearSelection();

    const bool tab      = event->key() == Qt::Key_Tab;
    const bool backTab  = event->key() == Qt::Key_Backtab
                         || (tab && event->modifiers().testFlag(Qt::ShiftModifier));
    QTextList* list = textCursor().currentList();

    if (list != nullptr && (tab || backTab)) {
        QTextListFormat format = list->format();
        format.setIndent(qMax(1, format.indent() + (backTab ? -1 : 1)));
        list->setFormat(format);
        event->accept();
        return;
    }
    QTextEdit::keyPressEvent(event);
}

bool DocumentRichEdit::selectPictureForMenu(QContextMenuEvent* event)
{
    // The cursor goes where the pointer is first, so the items act on what
    // was right-clicked rather than on wherever the cursor happened to be.
    // A picture under the pointer is selected instead of putting a caret
    // beside it, so §6's items act on the picture that was clicked.
    if (m_pictures->selectAt(event->pos())) {
        return true;
    }
    setTextCursor(cursorForPosition(event->pos()));
    return false;
}

QMenu* DocumentRichEdit::buildContextMenu(QContextMenuEvent* event)
{
    const bool onAPicture = selectPictureForMenu(event);

    QMenu* menu = createStandardContextMenu(event->pos());

    if (onAPicture) {
        // **The picture's own items first** (documents-editor-fixes-spec.md
        // §3.4). Qt's standard menu is seven general items long, and Size
        // and Align were below all of them; and its "Delete" sat two rows
        // from "Delete picture", which is a question nobody should have to
        // answer about a picture they have just selected.
        for (QAction* action : menu->actions()) {
            if (action->text().remove(QLatin1Char('&')).startsWith(QStringLiteral("Delete"))) {
                menu->removeAction(action);
            }
        }
        QMenu* pictureItems = new QMenu(menu);
        m_pictureActions->addItemsTo(pictureItems);
        QAction* firstGeneral = menu->actions().value(0);
        menu->insertActions(firstGeneral, pictureItems->actions());
        if (firstGeneral != nullptr) {
            menu->insertSeparator(firstGeneral);
        }
    }

    emit contextMenuBuilding(menu);
    return menu;
}

void DocumentRichEdit::contextMenuEvent(QContextMenuEvent* event)
{
    QMenu* menu = buildContextMenu(event);
    menu->exec(event->globalPos());
    delete menu;
}

// The three mouse events of a picture — select, resize, move — are the drag
// helper's, which is the one place that knows what a press is for
// (documents-editor-fixes-spec.md §4). Each returns whether it dealt with
// the event; anything it did not deal with is ordinary text editing.
void DocumentRichEdit::mousePressEvent(QMouseEvent* event)
{
    if (m_pictures->drag().handlePress(event)) {
        return;
    }
    QTextEdit::mousePressEvent(event);
}

void DocumentRichEdit::mouseMoveEvent(QMouseEvent* event)
{
    if (m_pictures->drag().handleMove(event)) {
        return;
    }

    QTextEdit::mouseMoveEvent(event);

    // The pointer says what a drag would do. Done after QTextEdit has had
    // its say, so it is this shape and not the I-beam that survives.
    m_pictures->drag().showDragCursorAt(event->pos());
}

void DocumentRichEdit::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_pictures->drag().handleRelease(event)) {
        return;
    }
    QTextEdit::mouseReleaseEvent(event);
}

void DocumentRichEdit::paintEvent(QPaintEvent* event)
{
    QTextEdit::paintEvent(event);

    // Over the page, never into it: the frame and its handles are the
    // editor's own drawing and are not part of the content, so nothing of
    // them reaches the saved HTML.
    QPainter painter(viewport());
    m_pictures->drawFrame(painter);
}

void DocumentRichEdit::setPageNumber(const QString& number)
{
    m_headingNumbers->setPageNumber(number);
}

QStringList DocumentRichEdit::headingNumbers() const
{
    return m_headingNumbers->numbers();
}

QString DocumentRichEdit::headingNumberAtCursor() const
{
    return m_headingNumbers->numberAt(textCursor());
}

int DocumentRichEdit::headingNumbersWidth() const
{
    return m_headingNumbers->widthNeeded();
}

// **The strip's width and reading mode's gutters, together.** Both want the
// left viewport margin, so one function sets it and each caller only says
// what it needs.
void DocumentRichEdit::reserveLeftMargin(int pixels)
{
    m_numbersWidth = pixels;
    applyMargins();
}

void DocumentRichEdit::resizeEvent(QResizeEvent* event)
{
    QTextEdit::resizeEvent(event);
    applyMargins();
}

void DocumentRichEdit::setReadingMode(bool on)
{
    if (m_readingMode == on) {
        return;
    }
    m_readingMode = on;

    // A little larger, not a different face: §3 asks for "slightly larger
    // type", and a manual read on watch is read at arm's length. The base
    // size is remembered rather than stepped, so turning it on and off ten
    // times does not grow the text ten times.
    QFont base = font();
    if (m_normalPointSize <= 0) {
        m_normalPointSize = base.pointSizeF();
    }
    base.setPointSizeF(on ? m_normalPointSize * 1.15 : m_normalPointSize);
    setFont(base);

    applyMargins();
}

// Reading mode centres the text in a column about 80 characters wide — the
// width a line can be read across without the eye losing its place — and
// leaves the rest as gutter. Off, there is no gutter and the only margin is
// the heading-number strip's.
void DocumentRichEdit::applyMargins()
{
    int gutter = 0;
    if (m_readingMode) {
        const int wanted    = QFontMetrics(font()).averageCharWidth() * 80;
        const int available = width() - m_numbersWidth;
        gutter              = qMax(0, (available - wanted) / 2);
    }
    m_gutter = gutter;
    setViewportMargins(m_numbersWidth + gutter, 0, gutter, 0);

    // The strip moves in with the text. Only its position: its width was
    // settled by whatever last called reserveLeftMargin(), and asking for
    // it again from here would call back into this function.
    if (m_headingNumbers != nullptr) {
        // Null during construction: a resize arrives before the strip exists.
        m_headingNumbers->reposition();
    }
}
