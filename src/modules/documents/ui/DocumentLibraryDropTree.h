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

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    // Which row, and which part of it, is under this point.
    const QTreeWidgetItem* rowAt(const QPoint& point, Where* where) const;

    Allow   m_allow;
    Perform m_perform;
};
