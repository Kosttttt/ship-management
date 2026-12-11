#include "DocumentPictureTools.h"

#include "DocumentPictureDrag.h"
#include "DocumentRichEdit.h"

#include <QAbstractTextDocumentLayout>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QUrl>
#include <QVariant>

namespace {

// Half a corner handle: eight pixels across, small enough not to hide the
// corner of a small picture and large enough to grab with a trackpad.
constexpr int kHandleReach = 8;

// No drag may squeeze a picture below this, or it would vanish into a dot
// too small to click again.
constexpr qreal kSmallestWidth = 24.0;

// How far a press travels before it is a drag and not a click.
constexpr int kDragThreshold = 8;

} // namespace

DocumentPictureTools::DocumentPictureTools(DocumentRichEdit* editor)
    : QObject(editor)
    , m_editor(editor)
    , m_drag(std::make_unique<DocumentPictureDrag>(*this, editor))
{
}

// Out of line because DocumentPictureDrag is only forward-declared in the
// header, which a unique_ptr member needs the destructor to be.
DocumentPictureTools::~DocumentPictureTools() = default;

bool DocumentPictureTools::selectAt(const QPoint& viewportPoint)
{
    QTextCursor found;
    if (!pictureCursorAt(viewportPoint, &found)) {
        clearSelection();
        return false;
    }

    m_cursor   = found;
    m_selected = true;

    // **The caret goes beside the picture, not over it**
    // (documents-editor-fixes-spec.md §3.4). Giving the editor the same
    // selection was the simple way to make Delete work, but Qt then washes
    // the whole selection in the highlight colour — so a picture went solid
    // blue the moment it was selected and could not be seen while it was
    // being resized, which is the one time it matters most. The frame and
    // the four handles say what is selected; Delete and Backspace are
    // handled by the editor against this class's own selection.
    QTextCursor beside = m_cursor;
    beside.setPosition(m_cursor.selectionEnd());
    m_editor->setTextCursor(beside);
    m_editor->viewport()->update();
    return true;
}

void DocumentPictureTools::clearSelection()
{
    if (!m_selected) {
        return;
    }
    m_selected = false;

    // Letting go of the picture ends any drag of it: a resize that
    // outlived its selection would act on nothing.
    m_drag->endResize();
    m_drag->cancelMove();
    m_editor->viewport()->update();
}

bool DocumentPictureTools::pictureCursorAt(const QPoint& viewportPoint, QTextCursor* cursor) const
{
    const QTextCursor at = m_editor->cursorForPosition(viewportPoint);

    // charFormat() describes the character *before* the cursor, and a click
    // snaps to whichever of the picture's two edges is nearer, so look at
    // this position and the next one along.
    for (int step = 0; step < 2; ++step) {
        QTextCursor probe = at;
        if (step == 1 && !probe.movePosition(QTextCursor::Right)) {
            break;
        }
        if (!probe.charFormat().isImageFormat()) {
            continue;
        }

        const int end = probe.position();
        QTextCursor selected = probe;
        selected.setPosition(end - 1);
        selected.setPosition(end, QTextCursor::KeepAnchor);
        *cursor = selected;
        return true;
    }
    return false;
}

QRect DocumentPictureTools::selectionRect() const
{
    if (!m_selected) {
        return QRect();
    }

    // The carets either side of the picture sit at its left and right edges
    // and are as tall as the line, which for a line holding only a picture
    // is the picture. Their union is therefore the picture.
    QTextCursor before = m_cursor;
    before.setPosition(m_cursor.selectionStart());
    QTextCursor after = m_cursor;
    after.setPosition(m_cursor.selectionEnd());

    return m_editor->cursorRect(before).united(m_editor->cursorRect(after));
}

QList<QRect> DocumentPictureTools::handles() const
{
    if (!m_selected) {
        return {};
    }

    const QRect  frame = selectionRect();
    const QPoint corners[] = {frame.topLeft(), frame.topRight(), frame.bottomLeft(),
                              frame.bottomRight()};

    QList<QRect> made;
    for (const QPoint& corner : corners) {
        made.append(QRect(corner.x() - kHandleReach, corner.y() - kHandleReach,
                          kHandleReach * 2, kHandleReach * 2));
    }
    return made;
}

void DocumentPictureTools::drawFrame(QPainter& painter) const
{
    if (!m_selected) {
        return;
    }

    const QRect frame = selectionRect();

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, false);

    QPen edge(QColor(38, 110, 190));
    edge.setWidth(1);
    painter.setPen(edge);
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(frame.adjusted(0, 0, -1, -1));

    painter.setBrush(Qt::white);
    for (const QRect& handle : handles()) {
        painter.drawRect(handle);
    }
    painter.restore();
}

QSizeF DocumentPictureTools::naturalSize() const
{
    if (!m_selected) {
        return QSizeF();
    }

    const QTextImageFormat picture = m_cursor.charFormat().toImageFormat();
    const QVariant         stored  = m_editor->document()->resource(
        QTextDocument::ImageResource, QUrl(picture.name()));

    QImage image = qvariant_cast<QImage>(stored);
    if (image.isNull()) {
        image = qvariant_cast<QPixmap>(stored).toImage();
    }
    if (!image.isNull()) {
        return QSizeF(image.size());
    }

    // Nothing stored to measure: what the page says is the best answer left.
    if (picture.width() > 0 && picture.height() > 0) {
        return QSizeF(picture.width(), picture.height());
    }
    return QSizeF();
}

QSizeF DocumentPictureTools::selectedSize() const
{
    if (!m_selected) {
        return QSizeF();
    }
    const QTextImageFormat picture = m_cursor.charFormat().toImageFormat();
    if (picture.width() > 0 && picture.height() > 0) {
        return QSizeF(picture.width(), picture.height());
    }
    return naturalSize();
}

void DocumentPictureTools::applySize(const QSizeF& size)
{
    if (!m_selected || size.width() <= 0 || size.height() <= 0) {
        return;
    }

    QTextImageFormat picture = m_cursor.charFormat().toImageFormat();
    picture.setWidth(qRound(size.width()));
    picture.setHeight(qRound(size.height()));

    // The image element's width and height, not the stored picture: the file
    // in `document_image` is never rewritten, so a resize costs no bytes and
    // loses no quality.
    m_cursor.setCharFormat(picture);
    m_editor->viewport()->update();
}


void DocumentPictureTools::reselectEndingAt(int position)
{
    // Built on the document, not copied from m_cursor: before the first
    // click m_cursor is null, and setPosition on a null cursor does nothing
    // at all. tst_DocumentPictures caught that — every size and alignment
    // read back as "no picture selected".
    QTextCursor again(m_editor->document());
    again.setPosition(position - 1);
    again.setPosition(position, QTextCursor::KeepAnchor);
    m_cursor   = again;
    m_selected = true;
    m_editor->viewport()->update();
}
