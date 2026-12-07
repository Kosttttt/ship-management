#pragma once

#include "app/AlertBanner.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QWidget>

class QFrame;
class QToolButton;

// The one-line "⚠ 90 certificates need attention · 4 vessels" in the window's
// header (documents-layout-spec.md §2.2), replacing the start-up banner.
//
// Three things changed from the banner it replaces:
//
// * **It is one line**, not a block across the top of the window. The banner
//   took the height of a row per vessel from the screen underneath it.
// * **It is always current.** The banner was a start-up snapshot, shown once
//   a day; this is rebuilt whenever the counts are, so it cannot say 90 when
//   the answer has become 89.
// * **It is always there** when something is outstanding, so the "show it at
//   start-up" part of alerts-spec.md §8 is met by its being on screen rather
//   than by a once-a-day toast. Hidden entirely when nothing needs attention,
//   because a line saying nothing is wrong is a line in the way.
//
// What has **not** changed is the list behind it: clicking opens the same
// per-vessel rows with the same View buttons, as a drop-down panel, and View
// does exactly what it did. That list is still AlertBanner, which is why this
// class holds one rather than redrawing its rows a second way.
class AttentionLine : public QWidget
{
    Q_OBJECT

public:
    explicit AttentionLine(QWidget* parent = nullptr);

    // Rebuilds the line and the panel behind it. An empty list hides both.
    //
    // `phrases` is each module's own words for its own total, in the order
    // the modules were swept — "93 certificates", "2 document reviews"
    // (step4-followups-spec.md §6). Passed in rather than worked out here,
    // because only the provider that counted knows what it counted; the
    // line's job is to join them. Empty falls back to counting everything as
    // certificates, which is what this line did before §6 and is wrong the
    // moment a second module reports anything.
    void setEntries(const QList<AlertBannerEntry>& entries, const QStringList& phrases = {});

    // What the line says, for a test to read without a window.
    QString summary() const;

    bool isPanelVisible() const;

signals:
    // Straight through from the panel, so the shell connects to one place.
    void viewRequested(IModule* module, const QString& vesselId);

private:
    void togglePanel();

    QToolButton* m_button = nullptr;
    QFrame*      m_panel  = nullptr;
    AlertBanner* m_list   = nullptr;
};
