#pragma once

#include "app/AlertBanner.h"

#include <QHash>
#include <QList>
#include <QStringList>

class IModule;

// One sweep of every module's alert providers (alerts-spec.md §6,
// documents-layout-spec.md §2.2).
//
// Split from MainWindow for size (CLAUDE.md §9), and because two things now
// need the same answers: the count on each section of the drop-down, and the
// attention line with its per-vessel list. Asking twice would be two sweeps
// that could disagree.
namespace AttentionCounts {

struct Totals {
    // One entry per (vessel, module) pair with something outstanding — what
    // the attention line's list shows.
    QList<AlertBannerEntry> entries;

    // What each module's section says: "Certificates (90)".
    QHash<IModule*, int> perModule;

    // **One phrase per provider that reported anything**, in its own words
    // and in the order the modules were swept: "93 certificates",
    // "2 document reviews" (step4-followups-spec.md §6).
    //
    // Built here rather than in the attention line, because this is where
    // the providers are: the line is handed the words and joins them.
    QStringList phrases;
};

// A module with no providers, or a null one, simply contributes nothing — a
// module that has nothing to report says so by reporting nothing.
Totals sweep(const QList<IModule*>& modules);

} // namespace AttentionCounts
