#include "modules/certificates/CertificateAlertProvider.h"

#include "core/Vessel.h"
#include "core/VesselRepository.h"

#include <QCoreApplication>
#include <QDate>
#include <QDebug>

CertificateAlertProvider::CertificateAlertProvider(VesselRepository&               vessels,
                                                   CertificateRepository&          certificates,
                                                   EndorsementRepository&          endorsements,
                                                   CertificateExtensionRepository& extensions,
                                                   CertificateAttachmentRepository& attachments,
                                                   AppSettingRepository&           appSettings,
                                                   const InstallationContext&      installation)
    : m_vessels(vessels)
    , m_rows(certificates, endorsements, extensions, attachments, appSettings)
    , m_installation(installation)
{
}

QList<VesselAttentionCount> CertificateAlertProvider::attentionByVessel() const
{
    QList<VesselAttentionCount> results;

    // VesselRepository::list() is already scope-correct: the whole fleet at
    // the office, this installation's one vessel at sea. Nothing extra is
    // needed here to honour that rule (CLAUDE.md §3).
    QList<Vessel> fleet;
    if (!m_vessels.list(&fleet)) {
        qWarning() << "Alert provider could not read the fleet:" << m_vessels.errorString();
        return results;
    }

    // Read once for the whole sweep, so every vessel is judged against the
    // same day — the same principle as CertificateListWidget::reload().
    const QDate today = QDate::currentDate();

    // The ⚠ filter, and nothing else: no category tab, no document filter and
    // no search. That is exactly what the drill-down opens the list on
    // (certificate-updates-spec.md §2), which is why the two counts agree.
    CertificateListCriteria criteria;
    criteria.status = CertificateStatusFilter::NeedsAttention;

    for (const Vessel& vessel : fleet) {
        QList<CertificateListRows::Row>           rows;
        QList<CertificateListRows::CategoryTally> tallies;
        if (!m_rows.build(vessel.id, criteria, today, &rows, &tallies)) {
            qWarning() << "Alert provider could not read certificates for" << vessel.name << ":"
                       << m_rows.errorString();
            continue;
        }

        // Only vessels with something outstanding belong in the result.
        if (!rows.isEmpty()) {
            results.append({vessel.id, vessel.name, static_cast<int>(rows.size())});
        }
    }

    // Order follows VesselRepository::list(), which is already alphabetical
    // and matches the toolbar selector — no extra sort needed.
    return results;
}

// step4-followups-spec.md §6. Spelled out rather than written with Qt's %n
// form, which needs a translation file to resolve and renders as
// "93 certificate(s)" without one — and this project ships no translations
// yet.
QString CertificateAlertProvider::itemNoun(int count) const
{
    return count == 1
               ? QCoreApplication::translate("CertificateAlertProvider", "1 certificate")
               : QCoreApplication::translate("CertificateAlertProvider", "%1 certificates")
                     .arg(count);
}
