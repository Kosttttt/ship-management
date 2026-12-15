#pragma once

#include "modules/documents/domain/DocumentSpace.h"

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
class QMenu;

class DocumentTreeMenu : public QObject
{
    Q_OBJECT

public:
    explicit DocumentTreeMenu(QWidget* parent);

    // The tree's current state, which decides what is enabled and what is
    // shown at all.
    //
    // `kind` is the document the selection is in, because that decides what
    // its children are **called**: sections in a Manual, pages in a
    // Collection (documents-discoverability-spec.md §4). §1 records what the
    // single word "page" cost — three folders created as pages of a manual.
    void update(bool hasSpace, bool hasPage, bool editable, bool withdrawing,
                SpaceKind kind = SpaceKind::Collection);

    // Opens the menu over the tree. With nothing under the pointer only the
    // "new one here" item is offered, because nothing else makes sense there
    // (§2.3).
    void popupAt(QWidget* host, const QPoint& globalWhere, bool onAPage);

signals:
    // **Anything the caller wants on this menu** — §2's Copy reference.
    // Emitted while the menu is being built, so an item added here is in
    // it when it opens. The same arrangement DocumentRichEdit uses, and
    // for the same reason: this class knows how a tree menu is laid out
    // and nothing about documents' numbering.
    void menuBuilding(QMenu* menu);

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
