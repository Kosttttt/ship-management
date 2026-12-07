#pragma once

#include <QString>

class QWidget;

// **What a module's screen should show when View is pressed on the attention
// line** (alerts-spec.md §7, step4-followups-spec.md §6).
//
// The shell knows which section a module's widget is, and the module knows
// what "the things needing attention" look like on its own screen. This is
// the one place the two meet: one `qobject_cast` per module, and nothing
// else in the shell needs to know that a certificate list has a filter or
// that documents have a register.
//
// Beside MainWindow rather than in it (CLAUDE.md §9): MainWindow was already
// at the ~300-line guideline, and this list grows by a line every time a
// module gains an alert provider.
namespace AttentionNavigation {

// Narrows `page` to whatever needs attention for `vesselId`, if that screen
// is one this knows. A screen it does not know is left as it is — the shell
// still switches to it, which is better than nothing happening at all.
void showWhatNeedsAttention(QWidget* page, const QString& vesselId);

} // namespace AttentionNavigation
