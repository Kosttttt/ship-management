#include "modules/certificates/domain/CertificateAttention.h"

bool needsAttention(const CertificateState& state, const AlertThresholds& thresholds, QDate today)
{
    switch (state.display) {
    case DisplayStatus::Expired:
    case DisplayStatus::SurveyOverdue:
    case DisplayStatus::Critical:
    case DisplayStatus::ExpiringSoon:
        // Unchanged by §3, and that includes a certificate under an active
        // short-term extension: the extension's own expiry has already been
        // put through the same thresholds, so it arrives here as one of these.
        return true;

    case DisplayStatus::SurveyDue:
        // The window is open. §3: it counts only in its last N days.
        //
        // An invalid close date cannot happen — a window is only reported as
        // open when the schedule found one — but if it ever did, counting it
        // is the safer of the two mistakes.
        if (!state.windowCloses.isValid()) {
            return true;
        }
        return today.daysTo(state.windowCloses) <= thresholds.surveyClosingDays;

    case DisplayStatus::DueSoon:
        // A window that has not opened yet. Never counted: there is nothing
        // to do about it today, and this is most of what used to fill the
        // attention line.
        return false;

    case DisplayStatus::Valid:
        return false;
    }
    return false;
}
