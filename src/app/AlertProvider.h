#pragma once

#include <QList>
#include <QString>

// One vessel's count from one module's AlertProvider (alerts-spec.md §3).
struct VesselAttentionCount {
    QString vesselId;
    QString vesselName;
    int     count = 0;
};

// What a module reports for the sidebar badge and the daily banner. A module
// owns what "needing attention" means for its own domain — MainWindow only
// ever asks "how many, for which vessels."
//
// Forward-declared in app/IModule.h since step 5; implemented for the first
// time here.
class AlertProvider
{
public:
    virtual ~AlertProvider() = default;

    // Only vessels with count > 0 belong in the result. Fleet-wide in OFFICE
    // mode, this installation's one vessel in VESSEL mode — never scoped to
    // whatever a toolbar selector happens to show right now.
    virtual QList<VesselAttentionCount> attentionByVessel() const = 0;

    // **The module's own words for a count, the number included**
    // (step4-followups-spec.md §6): "1 certificate" / "93 certificates",
    // "1 document review" / "2 document reviews".
    //
    // Added because the attention line read "⚠ 93 certificates need
    // attention" whatever the count was made of: it was written when
    // certificates were the only module, so step 4's document reviews were
    // counted as certificates. A provider is the only thing that knows what
    // it counted, so it is the thing that names it.
    //
    // Pure virtual on purpose: a module that reports a count must say what
    // the count is of, and a default would quietly go back to being wrong.
    virtual QString itemNoun(int count) const = 0;
};
