#pragma once

#include <QList>
#include <QString>
#include <QWidget>

class QAction;
class QHBoxLayout;
class QMenu;
class QToolButton;

// **A toolbar of icon groups that never cuts anything off**
// (documents-editor-redesign-spec.md §3, §11).
//
//     ↶ ↷ │ Heading 2 ▾ │ B I U │ • 1. ⇥ │ ▦ 🖼 🔗 │ ⚠ ⓘ │ »
//
// Groups are laid out left to right with a separator between them. When the
// window is too narrow for all of them, **whole groups move into a `»` menu**
// from the right — never half a group, and never a button silently clipped.
// That is the difference from QToolBar, whose own extension button clips at
// the item rather than at the group and cannot hold a widget such as a style
// drop-down.
//
// In `src/widgets/` because the next module with a formatting toolbar should
// not write this twice (`CLAUDE.md` §8): it holds no business rules and no
// SQL, and knows nothing about documents — it is handed actions and shows
// them.
//
// A group can have a **widget** on the bar (the style drop-down) and a list
// of equivalent **actions** for the menu, because a QWidget cannot be put
// into a QMenu. That is why addGroup() takes both: the two are the same
// group in its two shapes.
class IconToolbar : public QWidget
{
    Q_OBJECT

public:
    explicit IconToolbar(QWidget* parent = nullptr);

    // Adds a group. `name` titles its submenu in the overflow, so it is read
    // by a person: "Style", "Lists".
    //
    // `actions` are shown as tool buttons on the bar, unless `widget` is
    // given, in which case the widget is shown on the bar and the actions are
    // the same group's menu form.
    void addGroup(const QString& name, const QList<QAction*>& actions,
                  QWidget* widget = nullptr);

    // The `»` button, for a test to find and for a caller that wants to open
    // it. Hidden while everything fits.
    QToolButton* overflowButton() const { return m_overflow; }

    // The names of the groups currently in the overflow, in the order they
    // sit on the bar — so the last of them is the rightmost group, which is
    // the first one to move. For a test to assert what moved.
    QStringList overflowedGroups() const;

    // **Lays the bar out as if it were this wide.**
    //
    // Public for one reason: a widget that has never been shown is sent no
    // resize event, so `resize()` in a test changes `width()` and nothing
    // else happens. The overflow is exactly what §3 asks to be tested —
    // "overflow at a narrow width keeps every action reachable" — and a test
    // that cannot ask the question would have to show a window to do it.
    // tst_DocumentToolbar found this: both a wide bar and a narrow one
    // reported whatever the first lay-out, at the widget's default size,
    // had decided.
    void layOutFor(int availableWidth);

    // Every action this bar was given, in the order it was given them, so a
    // test can check that a narrow bar still offers all of them somewhere.
    QList<QAction*> allActions() const;

protected:
    // Groups move in and out as the column is dragged wider and narrower.
    void resizeEvent(QResizeEvent* event) override;

private:
    struct Group {
        QString         name;
        QList<QAction*> actions;
        QWidget*        onBar    = nullptr; // the container shown on the bar
        QMenu*          inMenu   = nullptr; // its submenu in the overflow
        bool            overflowed = false;
        QWidget*        separator  = nullptr;
    };

    // Decides how many groups fit and moves the rest. Called on every resize
    // and after every addGroup().
    void relayout();

    // The one implementation, given the width to work with.
    void layOut(int available);

    // The width the bar needs for the first `count` groups.
    int widthFor(int count) const;

    QHBoxLayout* m_row      = nullptr;
    QToolButton* m_overflow = nullptr;
    QMenu*       m_menu     = nullptr;

    QList<Group> m_groups;
};
