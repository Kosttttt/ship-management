#pragma once

#include <QList>
#include <QObject>
#include <QPoint>
#include <QRect>
#include <QSizeF>
#include <QTextCursor>

class QPainter;

class DocumentRichEdit;

// **Selecting, resizing and moving a picture with the mouse**
// (documents-editor-redesign-spec.md §6). The commands on the right-click
// menu are its other half, `DocumentPictureActions`.
//
// Click a picture and it gets a frame with four corner handles; drag a corner
// and it resizes, keeping its proportions; drag the picture itself and it
// moves to where it is let go.
//
// Before this round a picture went in at whatever size the insert code scaled
// it to and stayed there for ever: there was no way to make one smaller, and
// a photograph of a mooring deck filled the page.
//
// **What is stored, and what that leaves out.** The size is the image
// element's own width and height, and the alignment is the alignment of the
// paragraph the picture sits in. Both are ordinary HTML — `<img width= …>`
// and a paragraph alignment — so both survive save, publish, Compare and
// Preview, which §6 requires. The stored picture itself is untouched
// (`document_image`, immutable, scaled once on insert), so resizing costs no
// bytes and loses no quality on the way back up.
//
// **Not in this round, by §6:** free-floating pictures with text wrapping
// around them. QTextDocument has no float-with-wrap, so it would mean leaving
// the editor component, which §3 rules out for this round. A picture sits on
// its own line.
class DocumentPictureTools : public QObject
{
    Q_OBJECT

public:
    explicit DocumentPictureTools(DocumentRichEdit* editor);

    // Clicking: selects the picture under the point, or clears the selection
    // when there is none. Returns whether a picture is now selected.
    bool selectAt(const QPoint& viewportPoint);
    void clearSelection();
    bool hasSelection() const { return m_selected; }

    // The frame and its handles, drawn by the editor after its own painting.
    void drawFrame(QPainter& painter) const;

    // Which corner handle is under the point, if any. -1 for none.
    int handleAt(const QPoint& viewportPoint) const;

    // The four handles, in the order top-left, top-right, bottom-left,
    // bottom-right. Public so a test can see that a selected picture has
    // them and an unselected one has none.
    QList<QRect> handles() const;

    // Dragging a corner. The editor calls these from its mouse events.
    bool beginResize(const QPoint& viewportPoint);
    void updateResize(const QPoint& viewportPoint);
    void endResize();
    bool isResizing() const { return m_resizingHandle >= 0; }

    // §6: "drag to move". A press on the selected picture that then travels
    // more than a few pixels moves the picture to where it was let go.
    bool beginMove(const QPoint& viewportPoint);
    void endMove(const QPoint& viewportPoint);
    bool isMoving() const { return m_moving; }

    // The selected picture's size on the page, and the stored picture's own
    // pixel size. Public because the commands need both, and a test reads
    // the first to check a resize.
    QSizeF selectedSize() const;
    QSizeF naturalSize() const;

    // Applies a size to the selected picture. Public for the same reason.
    void applySize(const QSizeF& size);

    // The selected picture, as a cursor with its character selected, for the
    // commands to act on. An empty cursor when nothing is selected.
    const QTextCursor& selectedCursor() const { return m_cursor; }

    // After a command has replaced the picture: take the character ending at
    // `position` as the new selection.
    void reselectEndingAt(int position);

    // Where the selected picture is drawn, in viewport coordinates. Public
    // because the hit test uses it — a point anywhere inside this rectangle
    // is a point on the picture (documents-editor-fixes-spec.md §2.5) — and
    // because a test about where a right-click lands has to know where the
    // picture is.
    QRect selectionRect() const;

private:
    // The picture under a point: the cursor just after its character, which
    // is how a QTextDocument addresses an image.
    bool pictureCursorAt(const QPoint& viewportPoint, QTextCursor* cursor) const;

    DocumentRichEdit* m_editor = nullptr;

    // The selected picture: a cursor with the image character selected, so
    // the format can be read and written however the document changes around
    // it.
    QTextCursor m_cursor;
    bool        m_selected = false;

    int    m_resizingHandle = -1;
    bool   m_moving         = false;
    QSizeF m_sizeAtPress;
    QPoint m_pressedAt;
};
