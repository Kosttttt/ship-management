#include "modules/documents/ui/DocumentTreeMenu.h"

#include <QAction>
#include <QMenu>
#include <QWidget>

DocumentTreeMenu::DocumentTreeMenu(QWidget* parent)
    : QObject(parent)
{
    // QActions rather than buttons, so the menu and any later keyboard
    // shortcut share one object — and so a test can find them by name.
    m_newHere      = new QAction(tr("New page"), this);
    m_newChild     = new QAction(tr("New child page"), this);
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

void DocumentTreeMenu::update(bool hasSpace, bool hasPage, bool editable, bool withdrawing)
{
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

    menu.exec(globalWhere);
}
