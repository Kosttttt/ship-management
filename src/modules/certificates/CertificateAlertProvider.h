#pragma once

#include "app/AlertProvider.h"
#include "core/InstallationContext.h"
#include "modules/certificates/service/CertificateListRows.h"

class AppSettingRepository;
class CertificateAttachmentRepository;
class CertificateExtensionRepository;
class CertificateRepository;
class EndorsementRepository;
class VesselRepository;

// The certificates module's answer to "what needs attention, per vessel"
// (alerts-spec.md §4).
//
// **It counts through CertificateListRows** (certificate-updates-spec.md §3).
// It used to gather everything a second time and test `display != Valid`
// itself, and the comments in both places said the two had to agree or the
// badge and the list would disagree about the same certificate. They did
// agree — until the developer asked for an open survey window to stop
// counting, at which point two copies of the rule would have been two places
// to change it. Now the badge asks the service for the ⚠ filter's rows, once
// per vessel, and counts them: the badge and the filtered list cannot differ,
// because they are the same call.
class CertificateAlertProvider : public AlertProvider
{
public:
    CertificateAlertProvider(VesselRepository&                vessels,
                             CertificateRepository&           certificates,
                             EndorsementRepository&           endorsements,
                             CertificateExtensionRepository&  extensions,
                             CertificateAttachmentRepository& attachments,
                             AppSettingRepository&            appSettings,
                             const InstallationContext&       installation);

    QList<VesselAttentionCount> attentionByVessel() const override;

    // step4-followups-spec.md §6: "1 certificate" / "93 certificates", so
    // the attention line names this module's count in this module's words.
    QString itemNoun(int count) const override;

private:
    VesselRepository& m_vessels;

    // Mutable because build() records its own error string, and
    // attentionByVessel() is const by AlertProvider's contract. A reference
    // member would not have needed this; one held by value does.
    mutable CertificateListRows m_rows;

    // By value, never by reference — see InstallationContext.h.
    InstallationContext m_installation;
};
