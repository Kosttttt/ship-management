#include "app/AttentionNavigation.h"

#include "modules/certificates/ui/CertificateListWidget.h"
#include "modules/documents/ui/DocumentsWidget.h"

void AttentionNavigation::showWhatNeedsAttention(QWidget* page, const QString& vesselId)
{
    // Certificates: the list's own "needs attention" filter, which is the
    // same tick the reader could have set by hand (alerts-spec.md §7).
    if (auto* certificates = qobject_cast<CertificateListWidget*>(page)) {
        certificates->setNeedsAttentionFilter(true);
        return;
    }

    // Documents: the register, narrowed to the reviews that are due or
    // overdue, for the library the row named — an empty vessel id being the
    // Company library (step4-followups-spec.md §6).
    if (auto* documents = qobject_cast<DocumentsWidget*>(page)) {
        documents->showReviewsDue(vesselId);
        return;
    }
}
