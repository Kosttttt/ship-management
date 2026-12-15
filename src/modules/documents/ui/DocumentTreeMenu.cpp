#include "modules/documents/ui/DocumentTreeMenu.h"

#include "modules/documents/domain/DocumentWords.h"

#include <QAction>
#include <QMenu>
#include <QWidget>

DocumentTreeMenu::DocumentTreeMenu(QWidget* parent)
    : QObject(parent)
{
    // QActions rather than buttons, so the menu and any later keyboard
    // shortcut share one object — and so a test can find them by name.
    //
    // Their texts are set by update(), which is the only thing that knows
    // whether this document holds sections or pages (§4).
    // Through DocumentWords even here, so the words are in one place and
    // no literal "page" is left to be forgotten if update() is ever
    // reached late (§3.2).
    m_newHere      = new QAction(
        tr("New %1").arg(DocumentWords::child(SpaceKind::Collection)), this);
    m_newChild     = new QAction(
        tr("New %1").arg(DocumentWords::grandChild(SpaceKind::Collection)), this);
    m_up           = new QAction(tr("Move up"), this);
    m_down         = new QAction(tr("Move down"), this);
    m_moveTo       = new QAction(tr("Move to…"), this);
    m_delete       = new QAction(tr("Delete…"), this);
    m_undoWithdraw = new QAction(tr("Undo withdraw"), this);

    m_newHere->setObjectName(QStringLiteral("newPageAction"));
    m_newChild->setObjectName(QStringLiteral("newChildPageAction"));
    m_up->setObjectName(QStringLiteral("movePageUpAction"));
    m_down->setObjectName(QStringLiteral("movePageDownAction"));
    m_moveTo->setObjectName(QStringLiteral("movePageToAction"));
    m_delete->setObjectName(QStringLiteral("deletePageAction"));
    m_undoWithdraw->setObjectName(QStringLiteral("undoWithdrawAction"));

    connect(m_newHere, &QAction::triggered, this, &DocumentTreeMenu::newPageHere);
    connect(m_newChild, &QAction::triggered, this, &DocumentTreeMenu::newChildPage);
    connect(m_up, &QAction::triggered, this, &DocumentTreeMenu::moveUpRequested);
    connect(m_down, &QAction::triggered, this, &DocumentTreeMenu::moveDownRequested);
    connect(m_moveTo, &QAction::triggered, this, &DocumentTreeMenu::moveToRequested);
    connect(m_delete, &QAction::triggered, this, &DocumentTreeMenu::deleteRequested);
    connect(m_undoWithdraw, &QAction::triggered, this,
            &DocumentTreeMenu::undoWithdrawRequested);
}

void DocumentTreeMenu::update(bool hasSpace, bool hasPage, bool editable, bool withdrawing,
                              SpaceKind kind)
{
    // §4: a manual's children are sections, and "page" is not to appear in
    // its menus at all. The words come from one place so that twenty menu
    // items cannot disagree about them.
    m_newHere->setText(tr("New %1").arg(DocumentWords::child(kind)));
    m_newChild->setText(tr("New %1").arg(DocumentWords::grandChild(kind)));
    m_moveTo->setText(tr("Move %1 to…").arg(DocumentWords::child(kind)));
    m_delete->setText(tr("Delete %1…").arg(DocumentWords::child(kind)));

    m_newHere->setEnabled(hasSpace && editable);
    m_newChild->setEnabled(hasPage && editable);
    m_up->setEnabled(hasPage && editable);
    m_down->setEnabled(hasPage && editable);
    m_moveTo->setEnabled(hasPage && editable);
    m_delete->setEnabled(hasPage && editable);

    // Only while something is waiting to be withdrawn: an "undo" for
    // something nobody did is a question mark on the menu.
    m_undoWithdraw->setVisible(withdrawing);
    m_undoWithdraw->setEnabled(editable);
}

void DocumentTreeMenu::popupAt(QWidget* host, const QPoint& globalWhere, bool onAPage)
{
    QMenu menu(host);

    menu.addAction(m_newHere);
    if (onAPage) {
        menu.addAction(m_newChild);
        menu.addSeparator();
        menu.addAction(m_up);
        menu.addAction(m_down);
        menu.addAction(m_moveTo);
        menu.addSeparator();
        menu.addAction(m_delete);
        if (m_undoWithdraw->isVisible()) {
            menu.addAction(m_undoWithdraw);
        }
    }

    emit menuBuilding(&menu);

    menu.exec(globalWhere);
}
