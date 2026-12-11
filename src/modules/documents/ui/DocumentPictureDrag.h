#pragma once

#include <QPoint>
#include <QSizeF>

class DocumentPictureTools;
class DocumentRichEdit;
class QMouseEvent;

// **Dragging a selected picture** — a corner handle to resize it, the
// picture itself to move it (documents-editor-redesign-spec.md §6).
//
// Split out of DocumentPictureTools, which had reached 322 lines
// (documents-editor-fixes-spec.md §4; CLAUDE.md §9's ~300). The seam is
// where the state divides: *which* picture is selected, how big it is and
// where it is drawn belong to the picture, and are asked of
// DocumentPictureTools by every part of the editor; *where a press started
// and which corner it took hold of* exist only between a mouse-press and
// its release and are of no interest to anything else. They were four
// members of a class that otherwise describes a picture.
//
// It reads the selection through DocumentPictureTools rather than keeping
// its own copy, so there is one answer to "which picture" and a drag cannot
// act on a picture that has since been replaced by a command.
class DocumentPictureDrag
{
public:
    DocumentPictureDrag(DocumentPictureTools& pictures, DocumentRichEdit* editor);

    // **The editor's three mouse events**, each returning whether it dealt
    // with this one (documents-editor-fixes-spec.md §4). A press selects,
    // takes hold of a corner, or is left to the text; a move resizes or
    // shows that a move is under way; a release finishes either.
    //
    // Here rather than in the editor because this is the class that knows
    // what a press on a picture is for, and the editor's own three handlers
    // had become fifty lines of asking it.
    bool handlePress(QMouseEvent* event);
    bool handleMove(QMouseEvent* event);
    bool handleRelease(QMouseEvent* event);

    // The pointer shape over a corner handle, so the pointer says what a
    // drag would do. Left alone anywhere else.
    void showDragCursorAt(const QPoint& viewportPoint);

    // Which corner handle is under the point, if any. -1 for none.
    int handleAt(const QPoint& viewportPoint) const;

    // Dragging a corner. The editor calls these from its mouse events.
    bool beginResize(const QPoint& viewportPoint);
    void updateResize(const QPoint& viewportPoint);
    void endResize();
    bool isResizing() const { return m_resizingHandle >= 0; }

    // §6: "drag to move". A press on the selected picture that then travels
    // more than a few pixels moves the picture to where it was let go.
    bool beginMove(const QPoint& viewportPoint);
    void endMove(const QPoint& viewportPoint);

    // Drops a move without carrying it out, for when the picture it was
    // moving stops being the selected one.
    void cancelMove() { m_moving = false; }
    bool isMoving() const { return m_moving; }

private:
    DocumentPictureTools& m_pictures;
    DocumentRichEdit*     m_editor = nullptr;

    // Alive only between a press and its release.
    int    m_resizingHandle = -1;
    bool   m_moving         = false;
    QSizeF m_sizeAtPress;
    QPoint m_pressedAt;
};
