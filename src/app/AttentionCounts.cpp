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
            for (const VesselAttentionCount& vessel : provider->attentionByVessel()) {
                count += vessel.count;
                totals.entries.append({module, vessel.vesselId, vessel.vesselName,
                                       vessel.count});
            }
        }
        totals.perModule.insert(module, count);
    }
    return totals;
}
