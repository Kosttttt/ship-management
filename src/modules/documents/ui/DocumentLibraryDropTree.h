#pragma once

#include <QTreeWidget>

#include <functional>

// **The library tree, with drag and drop**
// (documents-editor-redesign-spec.md §8).
//
// A QTreeWidget that asks before it moves anything. It knows nothing about
// folders, documents or sections: it reports which row was dragged onto which,
// and whether the pointer was on that row or between two of them, and the
// screen's `DocumentLibraryDrops` decides and carries it out.
//
// That split is the point. The rules of what may move where are the library's,
// and the moves themselves are the existing move code (§8: "Each drop uses the
// existing move code, so the same rules and audit apply"). This class is only
// the gesture.
//
// **A drop that is not allowed shows a "no" cursor and does nothing** (§8).
// Qt draws that cursor for us as long as the drag is refused while the pointer
// is over the row, which is why `allow` is asked on every move of the mouse
// and not only on release.
class DocumentLibraryDropTree : public QTreeWidget
{
    Q_OBJECT

public:
    // Where the pointer was when the row was let go.
    enum class Where {
        On,    // on the row itself — into it
        Above, // between it and the row before — order
        Below  // between it and the row after
    };

    using Allow = std::function<bool(const QTreeWidgetItem* dragged,
                                     const QTreeWidgetItem* onto, Where where)>;
    using Perform = std::function<void(const QTreeWidgetItem* dragged,
                                       const QTreeWidgetItem* onto, Where where)>;

    explicit DocumentLibraryDropTree(QWidget* parent = nullptr);

    // Both are needed before anything can be dropped; until they are set the
    // tree refuses every drop, which is the safe way round.
    void setDropRules(Allow allow, Perform perform);

    // **The drop, without a mouse.** What `dropEvent` ends up calling, and
    // what a test calls: a QDrag cannot be driven from a test without a real
    // window and a real pointer, and the thing worth testing is the rules,
    // not Qt's drag machinery. Returns whether the move was allowed.
    bool dropOnto(const QTreeWidgetItem* dragged, const QTreeWidgetItem* onto, Where where);

signals:
    // **A row that cannot be selected was pressed and released on**
    // (documents-editor-fixes-spec.md §2.1).
    //
    // Qt emits `itemClicked` only for a row it is willing to select. The
    // library has one row that is deliberately a button rather than a thing
    // — "+ Add section" — and pressing it therefore announced nothing at
    // all. The row was there, the pointer landed on it, and nothing
    // happened.
    //
    // So this tree says so itself: on release, and only when the press and
    // the release were on the same row, which is what a button means by
    // "clicked".
    void unselectableItemClicked(QTreeWidgetItem* item);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    // Which row, and which part of it, is under this point.
    const QTreeWidgetItem* rowAt(const QPoint& point, Where* where) const;

    Allow   m_allow;
    Perform m_perform;

    // The unselectable row the current press started on, so that a press on
    // one row and a release on another counts as a click on neither.
    QTreeWidgetItem* m_pressedUnselectable = nullptr;
};
