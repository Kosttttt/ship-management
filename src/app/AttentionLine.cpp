#include "app/AttentionLine.h"

#include <QFrame>
#include <QToolButton>
#include <QVBoxLayout>

AttentionLine::AttentionLine(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("attentionLine"));

    m_button = new QToolButton(this);
    m_button->setObjectName(QStringLiteral("attentionLineButton"));
    // Flat and text-only: it is a line of writing that happens to be
    // clickable, not a button somebody has to notice.
    m_button->setAutoRaise(true);
    m_button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_button->setCursor(Qt::PointingHandCursor);
    m_button->setToolTip(tr("Click for the list, with a View button for each vessel."));

    // The panel is a child of the window rather than of the line, so it can
    // hang over the screen below without the header growing to fit it.
    m_panel = new QFrame(window());
    m_panel->setObjectName(QStringLiteral("attentionPanel"));
    m_panel->setFrameShape(QFrame::StyledPanel);
    m_panel->setAutoFillBackground(true);
    m_panel->setWindowFlags(Qt::Popup);
    m_panel->hide();

    m_list = new AlertBanner(m_panel);
    auto* panelLayout = new QVBoxLayout(m_panel);
    panelLayout->setContentsMargins(0, 0, 0, 0);
    panelLayout->addWidget(m_list);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_button);

    connect(m_button, &QToolButton::clicked, this, &AttentionLine::togglePanel);
    connect(m_list, &AlertBanner::viewRequested, this,
            [this](IModule* module, const QString& vesselId) {
                m_panel->hide(); // the list has done its job once View is pressed
                emit viewRequested(module, vesselId);
            });
    // Dismissing the list closes the panel rather than hiding the line: the
    // line is the permanent part now.
    connect(m_list, &AlertBanner::dismissed, m_panel, &QWidget::hide);

    hide();
}

void AttentionLine::setEntries(const QList<AlertBannerEntry>& entries,
                               const QStringList&             phrases)
{
    if (entries.isEmpty()) {
        // Nothing outstanding: no line at all (§2.2).
        m_panel->hide();
        m_button->setText(QString());
        hide();
        return;
    }

    // One entry per (vessel, module) pair, so the vessels are counted by id
    // rather than by entries — two modules outstanding on one ship is one
    // ship needing attention.
    //
    // **An empty id is not a vessel** (step4-followups-spec.md §6): the
    // Company library reports under one, and a library that belongs to the
    // whole company is not a ship with something outstanding.
    int         total = 0;
    QStringList vessels;
    for (const AlertBannerEntry& entry : entries) {
        total += entry.count;
        if (!entry.vesselId.isEmpty() && !vessels.contains(entry.vesselId)) {
            vessels.append(entry.vesselId);
        }
    }

    // §6's line: "⚠ 93 certificates · 2 document reviews need attention ·
    // 4 vessels". Each module's count in that module's own words, joined
    // with the same "·" the vessel count already used.
    //
    // The fallback is §2.2's old line, which called everything certificates:
    // reached only when nothing named its items, which cannot happen now
    // that AlertProvider::itemNoun() is pure virtual.
    QString what = phrases.join(QStringLiteral(" · "));
    if (what.isEmpty()) {
        what = total == 1 ? tr("1 certificate") : tr("%1 certificates").arg(total);
    }

    // The singular and plural words are chosen here rather than with Qt's
    // %n form, which needs a translation file to resolve and renders as
    // "90 certificate(s)" without one — and this project ships no
    // translations yet. One line the developer reads every day is worth not
    // having brackets in.
    const QString ships =
        vessels.size() == 1 ? tr("1 vessel") : tr("%1 vessels").arg(vessels.size());

    // No vessel at all — a Company-library review and nothing else — leaves
    // the vessel half off rather than saying "0 vessels".
    m_button->setText(vessels.isEmpty()
                          ? tr("⚠ %1 need attention").arg(what)
                          : tr("⚠ %1 need attention · %2").arg(what, ships));
    m_list->populate(entries);
    show();
}

QString AttentionLine::summary() const
{
    return m_button->text();
}

bool AttentionLine::isPanelVisible() const
{
    return !m_panel->isHidden();
}

void AttentionLine::togglePanel()
{
    if (!m_panel->isHidden()) {
        m_panel->hide();
        return;
    }

    // Under the line, right-aligned with it, so it reads as belonging to the
    // words that were clicked.
    m_panel->adjustSize();
    const QPoint below = mapToGlobal(QPoint(width() - m_panel->width(), height()));
    m_panel->move(below);
    m_panel->show();
}
