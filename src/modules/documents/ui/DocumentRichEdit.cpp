#include "modules/documents/ui/DocumentRichEdit.h"

#include "modules/documents/data/DocumentImageStore.h"
#include "modules/documents/ui/DocumentHeadingNumbers.h"
#include "modules/documents/ui/DocumentParagraphStyles.h"
#include "modules/documents/ui/DocumentPictureActions.h"
#include "modules/documents/ui/DocumentPictureTools.h"
#include "modules/documents/ui/WordPasteCleaner.h"

#include <QImage>
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QRegularExpression>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QTextList>
#include <QUrl>

namespace {

const char* const kImageScheme = "doc-image";

// A QTextDocument that resolves this module's picture references.
//
// Qt asks the document for any resource its content names, which is the one
// place a stored picture can be turned into bytes without the editor having
// to find and replace them itself.
class StoredImageDocument : public QTextDocument
{
public:
    StoredImageDocument(DocumentImageStore& images, QObject* parent)
        : QTextDocument(parent)
        , m_images(images)
    {
    }

protected:
    QVariant loadResource(int type, const QUrl& name) override
    {
        if (type == QTextDocument::ImageResource
            && name.scheme() == QLatin1String(kImageScheme)) {
            const QByteArray bytes = m_images.load(name.path());
            if (bytes.isEmpty()) {
                // A page referring to a picture that is not there draws as a
                // missing image. Far better than refusing to show the page:
                // the text is what the manual is for.
                return QVariant();
            }
            QImage image;
            image.loadFromData(bytes);
            return image;
        }
        return QTextDocument::loadResource(type, name);
    }

private:
    DocumentImageStore& m_images;
};

} // namespace

const char* DocumentRichEdit::imageScheme()
{
    return kImageScheme;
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
    QString imageId;
    if (!m_images.store(image, &imageId)) {
        *error = m_images.errorString();
        return false;
    }

    QTextImageFormat format;
    format.setName(QStringLiteral("%1:%2").arg(QLatin1String(kImageScheme), imageId));
    textCursor().insertImage(format);
    return true;
}

QString DocumentRichEdit::importDataUriImages(const QString& html)
{
    // `<img src="data:image/png;base64,…">`, which is how a web page and a
    // recent Word both put a picture on the clipboard.
    static const QRegularExpression pattern(
        QStringLiteral("src=\"data:(image/[A-Za-z0-9.+-]+);base64,([^\"]+)\""),
        QRegularExpression::CaseInsensitiveOption);

    QString result    = html;
    int     searchFrom = 0;

    while (true) {
        const QRegularExpressionMatch match = pattern.match(result, searchFrom);
        if (!match.hasMatch()) {
            break;
        }

        const QByteArray encoded =
            QByteArray::fromBase64(match.captured(2).toLatin1());

        QString imageId;
        if (!m_images.storeEncoded(encoded, &imageId)) {
            // Not a picture this program can read. The reference is left
            // alone rather than rewritten: it will draw as a missing image,
            // which is honest, and nothing else about the paste is lost.
            searchFrom = match.capturedEnd();
            continue;
        }

        const QString replacement =
            QStringLiteral("src=\"%1:%2\"").arg(QLatin1String(kImageScheme), imageId);
        result.replace(match.capturedStart(), match.capturedLength(), replacement);
        searchFrom = match.capturedStart() + replacement.size();
    }
    return result;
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
        const QString imported = importDataUriImages(source->html());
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

void DocumentRichEdit::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        // A corner handle first: it sits on the edge of the picture, so a
        // press there must mean resize and not select-and-move.
        if (m_pictures->beginResize(event->pos())) {
            event->accept();
            return;
        }
        if (m_pictures->selectAt(event->pos())) {
            // Selected; and if this press turns into a drag, it moves.
            m_pictures->beginMove(event->pos());
            event->accept();
            return;
        }
    }
    QTextEdit::mousePressEvent(event);
}

void DocumentRichEdit::mouseMoveEvent(QMouseEvent* event)
{
    if (m_pictures->isResizing()) {
        m_pictures->updateResize(event->pos());
        event->accept();
        return;
    }
    if (m_pictures->isMoving()) {
        viewport()->setCursor(Qt::DragMoveCursor);
        event->accept();
        return;
    }

    QTextEdit::mouseMoveEvent(event);

    // The pointer says what a drag would do. Done after QTextEdit has had
    // its say, so it is this shape and not the I-beam that survives.
    const int handle = m_pictures->handleAt(event->pos());
    if (handle >= 0) {
        viewport()->setCursor(handle == 0 || handle == 3 ? Qt::SizeFDiagCursor
                                                         : Qt::SizeBDiagCursor);
    }
}

void DocumentRichEdit::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_pictures->isResizing()) {
        m_pictures->endResize();
        event->accept();
        return;
    }
    if (m_pictures->isMoving()) {
        m_pictures->endMove(event->pos());
        viewport()->unsetCursor();
        event->accept();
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

void DocumentRichEdit::reserveLeftMargin(int pixels)
{
    setViewportMargins(pixels, 0, 0, 0);
}
