#pragma once

#include <QObject>
#include <QPoint>

class QAction;
class QWidget;

// The page tree's right-click menu (documents-layout-spec.md §2.3): which
// actions it offers, and which of them are offered at all.
//
// Split from DocumentTreePanel, which went past the size guideline when the
// buttons became a menu (CLAUDE.md §9). The seam is the one this module
// already uses twice over: the panel draws the tree and knows what is
// selected, DocumentTreeActions knows what each action **asks** before it
// writes, and this knows which actions exist and when they are worth
// offering.
//
// It decides no rule. "Undo withdraw" appears only while something is
// waiting to be withdrawn, and everything that writes is greyed on a
// read-only space — both of which are told to it, not worked out here.
class DocumentTreeMenu : public QObject
{
    Q_OBJECT

public:
    explicit DocumentTreeMenu(QWidget* parent);

    // The tree's current state, which decides what is enabled and what is
    // shown at all.
    void update(bool hasSpace, bool hasPage, bool editable, bool withdrawing);

    // Opens the menu over the tree. With nothing under the pointer only
    // New page is offered, because nothing else makes sense there (§2.3).
    void popupAt(QWidget* host, const QPoint& globalWhere, bool onAPage);

signals:
    void newPageHere();
    void newChildPage();
    void moveUpRequested();
    void moveDownRequested();
    void moveToRequested();
    void deleteRequested();
    void undoWithdrawRequested();

private:
    QAction* m_newHere        = nullptr;
    QAction* m_newChild       = nullptr;
    QAction* m_up             = nullptr;
    QAction* m_down           = nullptr;
    QAction* m_moveTo         = nullptr;
    QAction* m_delete         = nullptr;
    QAction* m_undoWithdraw   = nullptr;
};
