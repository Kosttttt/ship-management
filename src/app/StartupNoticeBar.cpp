#include "app/StartupNoticeBar.h"

#include <QLabel>
#include <QStatusBar>

StartupNoticeBar::StartupNoticeBar(QStatusBar* statusBar, const QString& base)
    : QObject(statusBar)
    , m_statusBar(statusBar)
    , m_base(base)
{
}

void StartupNoticeBar::show(const QString& text, const QString& linkText)
{
    if (text.isEmpty()) {
        return;
    }

    // Created on the first notice, because most starts have nothing to say
    // and an empty label would take a strip of the status bar for nothing.
    if (m_label == nullptr) {
        m_label = new QLabel(m_statusBar);
        m_label->setObjectName(QStringLiteral("startupNoticeLabel"));
        m_label->setTextFormat(Qt::RichText);
        m_label->setOpenExternalLinks(false); // it opens a screen, not a browser
        connect(m_label, &QLabel::linkActivated, this, [this] { emit linkPressed(); });
        m_statusBar->addWidget(m_label, 1);
    }

    // Escaped: the reason carries a folder path, and a path with an & or a <
    // in it would otherwise be swallowed by the rich text.
    QString line = m_base.toHtmlEscaped() + QStringLiteral("   |   ") + text.toHtmlEscaped();
    if (!linkText.isEmpty()) {
        // A real link, so it is obviously pressable — the old line said "see
        // Settings" and left the reader to find the section (§1).
        line += QStringLiteral(" <a href=\"backup\">%1</a>").arg(linkText.toHtmlEscaped());
    }
    m_label->setText(line);
}
