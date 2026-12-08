#include "widgets/IconToolbar.h"

#include <QAction>
#include <QFrame>
#include <QHBoxLayout>
#include <QMenu>
#include <QResizeEvent>
#include <QToolButton>

namespace {

// A thin vertical rule between groups, as in the mockup's "│".
QWidget* makeSeparator(QWidget* parent)
{
    auto* line = new QFrame(parent);
    line->setObjectName(QStringLiteral("iconToolbarSeparator"));
    line->setFrameShape(QFrame::VLine);
    line->setFrameShadow(QFrame::Sunken);
    return line;
}

} // namespace

IconToolbar::IconToolbar(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("iconToolbar"));

    m_row = new QHBoxLayout(this);
    m_row->setContentsMargins(0, 0, 0, 0);
    m_row->setSpacing(2);

    m_overflow = new QToolButton(this);
    m_overflow->setObjectName(QStringLiteral("iconToolbarOverflow"));
    m_overflow->setText(QStringLiteral("»"));
    m_overflow->setToolTip(tr("More formatting"));
    m_overflow->setPopupMode(QToolButton::InstantPopup);
    m_overflow->setAutoRaise(true);
    m_overflow->hide();

    m_menu = new QMenu(m_overflow);
    m_overflow->setMenu(m_menu);

    // The overflow sits at the right-hand end, after a stretch, so the groups
    // stay packed to the left.
    m_row->addStretch(1);
    m_row->addWidget(m_overflow);
}

void IconToolbar::addGroup(const QString& name, const QList<QAction*>& actions,
                           QWidget* widget)
{
    Group group;
    group.name    = name;
    group.actions = actions;

    // The bar form: the given widget, or a row of tool buttons.
    auto* container = new QWidget(this);
    auto* row       = new QHBoxLayout(container);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);

    if (widget != nullptr) {
        widget->setParent(container);
        row->addWidget(widget);
    } else {
        for (QAction* action : actions) {
            auto* button = new QToolButton(container);
            button->setObjectName(action->objectName() + QStringLiteral("Button"));
            button->setDefaultAction(action);
            button->setAutoRaise(true);
            // Icon only when there is one: an action with no icon would draw
            // as an empty square.
            button->setToolButtonStyle(action->icon().isNull() ? Qt::ToolButtonTextOnly
                                                              : Qt::ToolButtonIconOnly);
            row->addWidget(button);
        }
    }
    group.onBar = container;

    // The menu form: a submenu of the same actions. Built now and kept, so
    // the actions are only ever added to it once — a QAction in two places
    // stays one action, which is what keeps the checked state in step.
    group.inMenu = new QMenu(name, m_menu);
    for (QAction* action : actions) {
        group.inMenu->addAction(action);
    }

    group.separator = makeSeparator(this);

    // Before the stretch and the overflow button, which are the last two
    // items in the row.
    const int insertAt = m_row->count() - 2;
    m_row->insertWidget(insertAt, group.separator);
    m_row->insertWidget(insertAt + 1, group.onBar);

    // No rule before the first group.
    group.separator->setVisible(!m_groups.isEmpty());

    m_groups.append(group);
    relayout();
}

QStringList IconToolbar::overflowedGroups() const
{
    QStringList names;
    for (const Group& group : m_groups) {
        if (group.overflowed) {
            names.append(group.name);
        }
    }
    return names;
}

QList<QAction*> IconToolbar::allActions() const
{
    QList<QAction*> actions;
    for (const Group& group : m_groups) {
        actions.append(group.actions);
    }
    return actions;
}

int IconToolbar::widthFor(int count) const
{
    int needed = 0;
    for (int index = 0; index < count && index < m_groups.size(); ++index) {
        needed += m_groups.at(index).onBar->sizeHint().width();
        if (index > 0) {
            needed += m_groups.at(index).separator->sizeHint().width();
        }
        needed += m_row->spacing() * 2;
    }
    return needed;
}

void IconToolbar::layOutFor(int availableWidth)
{
    layOut(availableWidth);
}

void IconToolbar::relayout()
{
    layOut(width());
}

void IconToolbar::layOut(int available)
{
    if (m_groups.isEmpty()) {
        return;
    }

    // How many groups fit, counting from the left. The overflow button's own
    // width is reserved whenever anything is going to be hidden, so the
    // decision does not oscillate between two widths.
    const int reserve   = m_overflow->sizeHint().width() + m_row->spacing();

    int fitting = m_groups.size();
    if (available > 0) {
        while (fitting > 0 && widthFor(fitting) > available - (fitting < m_groups.size() ? reserve : 0)) {
            --fitting;
        }
        // Everything hidden would be a bar that shows nothing: the first
        // group stays, and the rest go to the menu. A toolbar narrower than
        // one group is a column nobody can work in anyway.
        if (fitting == 0) {
            fitting = 1;
        }
    }

    m_menu->clear();
    bool anyShown = false;
    for (int index = 0; index < m_groups.size(); ++index) {
        Group&     group      = m_groups[index];
        const bool overflowed = index >= fitting;

        group.overflowed = overflowed;
        group.onBar->setVisible(!overflowed);
        // The rule belongs to the group on its left, so it goes when either
        // side goes — and never shows before the leftmost visible group.
        group.separator->setVisible(!overflowed && anyShown);
        if (!overflowed) {
            anyShown = true;
        } else {
            m_menu->addMenu(group.inMenu);
        }
    }

    m_overflow->setVisible(fitting < m_groups.size());
}

void IconToolbar::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    relayout();
}
