#pragma once

#include <QObject>
#include <QString>

class QLabel;
class QStatusBar;

// **The line in the status bar about something that happened while starting**
// — today only the automatic backup (database-backup-spec §4,
// documents-discoverability-spec.md §7).
//
// §1 records what the old line got wrong: it appeared at every start, said
// only "Automatic backup did not run — see Settings", and left the reader to
// find the section themselves. §7's answer is that the line says **why** and
// carries a link that opens Settings → Database backup.
//
// A QLabel rather than QStatusBar::showMessage(), because a status-bar
// message is plain text and cannot carry a link. Its own class because a
// status line that renders rich text, escapes what it is given and reports a
// press is three things MainWindow should not have to hold (CLAUDE.md §9).
class StartupNoticeBar : public QObject
{
    Q_OBJECT

public:
    // `base` is the node line the status bar already shows. The notice is
    // added to it rather than replacing it, because both say what this copy
    // is doing (first-run-wizard-spec §9).
    StartupNoticeBar(QStatusBar* statusBar, const QString& base);

    // `linkText` empty means a plain line with nothing to press. An empty
    // `text` shows nothing at all, which is what most starts want.
    void show(const QString& text, const QString& linkText);

signals:
    // The link was pressed.
    void linkPressed();

private:
    QStatusBar* m_statusBar = nullptr;
    QLabel*     m_label     = nullptr;
    QString     m_base;
};
