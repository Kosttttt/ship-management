#include "app/AttentionCounts.h"

#include "app/AlertProvider.h"
#include "app/IModule.h"

AttentionCounts::Totals AttentionCounts::sweep(const QList<IModule*>& modules)
{
    Totals totals;

    for (IModule* module : modules) {
        if (module == nullptr) {
            continue;
        }

        int count = 0;
        for (AlertProvider* provider : module->alertProviders()) {
            if (provider == nullptr) {
                continue;
            }

            // Counted per provider as well as per module, so each provider
            // names its own total: one module may report two different kinds
            // of thing one day, and "93 certificates · 4 surveys" is then
            // two phrases rather than one wrong one (§6).
            int fromProvider = 0;
            for (const VesselAttentionCount& vessel : provider->attentionByVessel()) {
                count += vessel.count;
                fromProvider += vessel.count;
                totals.entries.append({module, vessel.vesselId, vessel.vesselName,
                                       vessel.count, provider->itemNoun(vessel.count)});
            }
            if (fromProvider > 0) {
                totals.phrases.append(provider->itemNoun(fromProvider));
            }
        }
        totals.perModule.insert(module, count);
    }
    return totals;
}
