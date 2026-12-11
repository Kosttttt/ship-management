#include "modules/documents/ui/DocumentPictureDrag.h"

#include "modules/documents/ui/DocumentPictureTools.h"
#include "modules/documents/ui/DocumentRichEdit.h"

#include <QList>
#include <QMouseEvent>
#include <QRect>
#include <QTextCursor>
#include <QTextImageFormat>

namespace {

// No drag may squeeze a picture below this, or it would vanish into a dot
// too small to click again.
constexpr qreal kSmallestWidth = 24.0;

// How far a press travels before it is a drag and not a click.
constexpr int kDragThreshold = 8;

} // namespace

DocumentPictureDrag::DocumentPictureDrag(DocumentPictureTools& pictures,
                                         DocumentRichEdit*     editor)
    : m_pictures(pictures)
    , m_editor(editor)
{
}

int DocumentPictureDrag::handleAt(const QPoint& viewportPoint) const
{
    const QList<QRect> grab = m_pictures.handles();
    for (int index = 0; index < grab.size(); ++index) {
        if (grab.at(index).contains(viewportPoint)) {
            return index;
        }
    }
    return -1;
}

bool DocumentPictureDrag::beginResize(const QPoint& viewportPoint)
{
    const int handle = handleAt(viewportPoint);
    if (handle < 0) {
        return false;
    }

    m_resizingHandle = handle;
    m_pressedAt      = viewportPoint;
    m_sizeAtPress    = m_pictures.selectedSize();
    return true;
}

void DocumentPictureDrag::updateResize(const QPoint& viewportPoint)
{
    if (m_resizingHandle < 0 || m_sizeAtPress.width() <= 0) {
        return;
    }

    // A left-hand handle grows the picture dragged leftwards, a right-hand
    // one dragged right.
    const bool leftSide = m_resizingHandle == 0 || m_resizingHandle == 2;
    const int  travel   = viewportPoint.x() - m_pressedAt.x();

    qreal width = m_sizeAtPress.width() + (leftSide ? -travel : travel);
    width       = qBound(kSmallestWidth, width, qreal(m_editor->viewport()->width()));

    // §6: "keeping its proportions" — the height follows from the width, so
    // no drag can ever squash a picture.
    const qreal ratio = m_sizeAtPress.height() / m_sizeAtPress.width();
    m_pictures.applySize(QSizeF(width, width * ratio));
}

void DocumentPictureDrag::endResize()
{
    m_resizingHandle = -1;
}

bool DocumentPictureDrag::beginMove(const QPoint& viewportPoint)
{
    if (!m_pictures.hasSelection() || handleAt(viewportPoint) >= 0
        || !m_pictures.selectionRect().contains(viewportPoint)) {
        return false;
    }
    m_moving    = true;
    m_pressedAt = viewportPoint;
    return true;
}

void DocumentPictureDrag::endMove(const QPoint& viewportPoint)
{
    if (!m_moving) {
        return;
    }
    m_moving = false;

    if ((viewportPoint - m_pressedAt).manhattanLength() < kDragThreshold) {
        return; // A click, not a drag.
    }

    const QTextCursor selection = m_pictures.selectedCursor();
    const int         start     = selection.selectionStart();
    const int         end       = selection.selectionEnd();
    int               to = m_editor->cursorForPosition(viewportPoint).position();
    if (to >= start && to <= end) {
        return; // Let go on itself.
    }

    const QTextImageFormat picture = selection.charFormat().toImageFormat();

    QTextCursor edit = selection;
    edit.beginEditBlock();
    edit.removeSelectedText();
    if (to > end) {
        to -= end - start; // Taking it out shifted everything after it.
    }
    edit.setPosition(to);
    edit.insertImage(picture);
    edit.endEditBlock();

    // The picture it just put down is the selected one: asked of the tools,
    // which is the one place that holds that answer.
    m_pictures.reselectEndingAt(edit.position());
    m_editor->viewport()->update();
}

bool DocumentPictureDrag::handlePress(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        return false;
    }

    // A corner handle first: it sits on the edge of the picture, so a press
    // there must mean resize and not select-and-move.
    if (beginResize(event->pos())) {
        event->accept();
        return true;
    }
    if (m_pictures.selectAt(event->pos())) {
        // Selected; and if this press turns into a drag, it moves.
        beginMove(event->pos());
        event->accept();
        return true;
    }
    return false;
}

bool DocumentPictureDrag::handleMove(QMouseEvent* event)
{
    if (isResizing()) {
        updateResize(event->pos());
        event->accept();
        return true;
    }
    if (isMoving()) {
        m_editor->viewport()->setCursor(Qt::DragMoveCursor);
        event->accept();
        return true;
    }
    return false;
}

bool DocumentPictureDrag::handleRelease(QMouseEvent* event)
{
    if (isResizing()) {
        endResize();
        event->accept();
        return true;
    }
    if (isMoving()) {
        endMove(event->pos());
        m_editor->viewport()->unsetCursor();
        event->accept();
        return true;
    }
    return false;
}

void DocumentPictureDrag::showDragCursorAt(const QPoint& viewportPoint)
{
    const int handle = handleAt(viewportPoint);
    if (handle < 0) {
        return;
    }
    m_editor->viewport()->setCursor(handle == 0 || handle == 3 ? Qt::SizeFDiagCursor
                                                              : Qt::SizeBDiagCursor);
}
