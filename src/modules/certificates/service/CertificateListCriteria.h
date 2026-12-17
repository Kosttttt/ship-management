#pragma once

#include "modules/certificates/domain/Certificate.h"

#include <QString>

// **What the certificate list is being asked to show**
// (certificate-updates-spec.md §1 and §2).
//
// One struct rather than four parameters, because that is what the screen
// now has: a category tab, a Status drop-down, a Document drop-down and a
// search box, all of which narrow the same list and all of which combine
// (AND). `CertificateListRows::build()` used to take a category and a bool;
// adding two more parameters and a string to that signature would have made
// every call site a row of unlabelled arguments.
//
// It lives in a header of its own, beside the service that reads it, so that
// `CertificateListFilterBar` can include the three types it has to produce
// without pulling in the whole row-building service. The UI layer including
// a service header is the direction dependencies are allowed to point
// (`CLAUDE.md` §4).

// The Status drop-down's entries, in the order §2's table lists them.
enum class CertificateStatusFilter {
    // Everything. The default, and what "Clear filters" returns to.
    All,

    // The §3 rule — exactly what the attention line, the sidebar badge and
    // the category marks count, because all four ask the same function.
    NeedsAttention,

    // Expiry is past. An active short-term extension is judged on its own
    // date, so a certificate whose extension has run out lands here too.
    Expired,

    // Critical or Expiring Soon: inside the expiring-soon threshold.
    ExpiringSoon,

    // A survey window closed with nothing to satisfy it.
    SurveyOverdue,

    // Today is inside a window.
    SurveyWindowOpen,

    // A window opens within the due-soon threshold but has not opened yet.
    SurveyDueSoon,

    // An extension is active, whatever it says about expiry.
    ShortTermExtension,

    // No expiry date at all.
    DoesNotExpire

    // "No issue date" joins this list in Part B (§6), once an issue date can
    // be absent. Deliberately not added now: there is nothing it could match.
};

// The Document drop-down (§2). "With document" counts whichever document the
// certificate is showing, which from Part B (§7) may be a short-term one.
enum class CertificateDocumentFilter {
    All,
    WithDocument,
    WithoutDocument
};

struct CertificateListCriteria {
    // The selected tab. Unset means All and filters nothing — the same pun
    // the category parameter has always used, and the only value no stored
    // certificate can carry.
    CertificateCategory category = CertificateCategory::Unset;

    CertificateStatusFilter   status   = CertificateStatusFilter::All;
    CertificateDocumentFilter document = CertificateDocumentFilter::All;

    // Plain text, matched as a case-insensitive "contains" across seven
    // fields by CertificateSearch::matches(). Empty matches everything.
    QString searchText;

    // Whether anything is narrowing the list besides the category tab.
    //
    // The tab is left out on purpose: §2 keeps "Showing 12 of 87" and the
    // empty-state message for the filters, and a tab that holds nothing is
    // already explained by its own "(0)".
    bool isNarrowing() const
    {
        return status != CertificateStatusFilter::All
               || document != CertificateDocumentFilter::All
               || !searchText.trimmed().isEmpty();
    }
};
