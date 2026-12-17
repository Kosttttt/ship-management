#include "modules/certificates/service/CertificateListRows.h"

#include "core/AppSettingRepository.h"
#include "modules/certificates/data/CertificateAttachmentRepository.h"
#include "modules/certificates/data/CertificateExtensionRepository.h"
#include "modules/certificates/data/CertificateRepository.h"
#include "modules/certificates/data/EndorsementRepository.h"
#include "modules/certificates/domain/CertificateAttention.h"
#include "modules/certificates/service/CertificateSearch.h"

#include <QDebug>
#include <QHash>

namespace {

// The tally for one category, or the All entry when asked for Unset.
//
// Null when a row carries a category that is not in the list, which no
// stored certificate can: migration 005's CHECK and the repository both
// refuse Unset. Such a row is then simply not counted rather than counted
// somewhere misleading.
CertificateListRows::CategoryTally* tallyFor(QList<CertificateListRows::CategoryTally>* tallies,
                                             CertificateCategory                        category)
{
    for (CertificateListRows::CategoryTally& tally : *tallies) {
        if (tally.category == category) {
            return &tally;
        }
    }
    return nullptr;
}

// certificate-updates-spec.md §2's Status table, one entry at a time.
//
// Every one of these is a question about the computed state rather than about
// stored data, which is why the whole table lives on this side of the
// boundary: a widget could not answer a single row of it.
bool matchesStatus(const CertificateListRows::Row& row, CertificateStatusFilter status,
                   const AlertThresholds& thresholds, QDate today)
{
    switch (status) {
    case CertificateStatusFilter::All:
        return true;

    case CertificateStatusFilter::NeedsAttention:
        // §3's one function, the same one the tallies and the sidebar badge
        // ask. "Exactly what the attention line counts" is a requirement, and
        // this is how it is kept true.
        return needsAttention(row.state, thresholds, today);

    case CertificateStatusFilter::Expired:
        // Covers an extension that has run out as well: the extension's own
        // date goes through the same thresholds, so it arrives as Expired.
        return row.state.expiry == ExpirySeverity::Expired;

    case CertificateStatusFilter::ExpiringSoon:
        // §2: "Critical or Expiring Soon (within the expiring-soon
        // threshold)" — one entry for both tiers, because a person looking
        // for what runs out soon does not want to pick between them.
        return row.state.expiry == ExpirySeverity::Critical
               || row.state.expiry == ExpirySeverity::ExpiringSoon;

    case CertificateStatusFilter::SurveyOverdue:
        return row.state.survey == SurveySeverity::Overdue;

    case CertificateStatusFilter::SurveyWindowOpen:
        return row.state.survey == SurveySeverity::InWindow;

    case CertificateStatusFilter::SurveyDueSoon:
        return row.state.survey == SurveySeverity::DueSoon;

    case CertificateStatusFilter::ShortTermExtension:
        return row.state.activeExtensionExpiry.has_value();

    case CertificateStatusFilter::DoesNotExpire:
        return row.certificate.neverExpires();
    }
    return true;
}

bool matchesDocument(const CertificateListRows::Row& row, CertificateDocumentFilter document)
{
    switch (document) {
    case CertificateDocumentFilter::All:
        return true;
    case CertificateDocumentFilter::WithDocument:
        return row.hasDocument;
    case CertificateDocumentFilter::WithoutDocument:
        return !row.hasDocument;
    }
    return true;
}

} // namespace

QList<CertificateCategory> CertificateListRows::categoryOrder()
{
    return {CertificateCategory::Unset, CertificateCategory::Statutory,
            CertificateCategory::Class, CertificateCategory::Equipment,
            CertificateCategory::Other};
}

CertificateListRows::CertificateListRows(CertificateRepository&           repository,
                                         EndorsementRepository&           endorsements,
                                         CertificateExtensionRepository&  extensions,
                                         CertificateAttachmentRepository& attachments,
                                         AppSettingRepository&            appSettings)
    : m_repository(repository)
    , m_endorsements(endorsements)
    , m_extensions(extensions)
    , m_attachments(attachments)
    , m_appSettings(appSettings)
{
}

AlertThresholds CertificateListRows::thresholds()
{
    // settings-app-setting-spec §7: the one place an AppSetting (core)
    // becomes an AlertThresholds (this module), translated a field at a time
    // on this side of the boundary. Core knows nothing about AlertThresholds.
    //
    // A failed read leaves the hardcoded defaults in place: a list that still
    // shows something reasonable beats one that shows nothing, the same call
    // step 7 made for unreadable endorsements.
    AppSetting      setting;
    AlertThresholds values;
    if (m_appSettings.read(&setting)) {
        values.criticalDays      = setting.criticalDays;
        values.expiringSoonDays  = setting.expiringSoonDays;
        values.dueSoonDays       = setting.dueSoonDays;
        values.surveyClosingDays = setting.surveyClosingDays;
    } else {
        qWarning() << "Could not read alert thresholds, using defaults:"
                   << m_appSettings.errorString();
    }
    return values;
}

bool CertificateListRows::build(const QString& vesselId, const CertificateListCriteria& criteria,
                                QDate today, QList<Row>* rows, QList<CategoryTally>* tallies)
{
    m_errorString.clear();
    rows->clear();

    // All five, always, and before anything can fail: a tab that vanished
    // when its category emptied would move the others under the cursor, and a
    // vessel that cannot be read should show five zeros rather than no tabs.
    tallies->clear();
    for (CertificateCategory entry : categoryOrder()) {
        CategoryTally tally;
        tally.category = entry;
        tallies->append(tally);
    }

    QList<Certificate> certificates;
    if (!m_repository.list(vesselId, &certificates)) {
        m_errorString = m_repository.errorString();
        return false;
    }

    const AlertThresholds alertThresholds = thresholds();

    // §2: "Read the active attachments for the vessel in one query, not one
    // per row." An unreadable set is treated as none, the same judgment the
    // endorsements and extensions below already get.
    QHash<QString, CertificateAttachment> attachments;
    if (!m_attachments.listActiveForVessel(vesselId, &attachments)) {
        qWarning() << "Could not load the vessel's attachments:" << m_attachments.errorString();
    }

    for (const Certificate& certificate : certificates) {
        // One list() per certificate: an N+1 pattern, deliberately not
        // batched at the fleet sizes this app targets
        // (certificate-list-status-spec §8).
        QList<Endorsement> endorsements;
        if (!m_endorsements.list(certificate.id, &endorsements)) {
            // A certificate whose endorsements cannot be read is still worth
            // showing; it simply looks as though it has none.
            qWarning() << "Could not load endorsements for" << certificate.name << ":"
                       << m_endorsements.errorString();
        }

        // certificate-extension-spec §3/§6: an active extension's date is
        // what the state is computed against, with the survey schedule
        // suppressed. This is now the only place in the program that looks
        // one up for that purpose — the alert provider used to do it a second
        // time and now comes through here (§3).
        //
        // An unreadable extension is treated as "none", the same judgment
        // already made for an unreadable endorsement list.
        std::optional<CertificateExtension> extension;
        if (!m_extensions.findActiveFor(certificate.id, &extension)) {
            qWarning() << "Could not load the short-term extension for" << certificate.name << ":"
                       << m_extensions.errorString();
        }

        const std::optional<QDate> extensionExpiry =
            extension.has_value() ? std::optional<QDate>(extension->expiryDate) : std::nullopt;

        Row row;
        row.certificate = certificate;
        row.state = computeCertificateState(certificate, endorsements, alertThresholds, today,
                                            extensionExpiry);

        const auto attachment = attachments.constFind(certificate.id);
        if (attachment != attachments.constEnd()) {
            row.hasDocument = true;
            row.attachedAt  = attachment->createdAt;
        }

        const bool outstanding = needsAttention(row.state, alertThresholds, today);

        CategoryTally* ownTally = tallyFor(tallies, certificate.category);
        CategoryTally* allTally = tallyFor(tallies, CertificateCategory::Unset);

        // Counted and marked before any filter, including the category tab:
        // §2 keeps both of these on the whole vessel, so that the statutory
        // tab is marked while somebody is standing on Class and reads its own
        // number whichever tab is open.
        if (ownTally != nullptr) {
            ++ownTally->count;
            if (outstanding) {
                ownTally->needsAttention = true;
            }
        }
        ++allTally->count;
        if (outstanding) {
            allTally->needsAttention = true;
        }

        // The selected tab. Unset means All, which filters nothing.
        if (criteria.category != CertificateCategory::Unset
            && certificate.category != criteria.category) {
            continue;
        }

        // The three filters of §1 and §2, all of which combine (AND) with
        // each other and with the tab above.
        if (!matchesStatus(row, criteria.status, alertThresholds, today)) {
            continue;
        }
        if (!matchesDocument(row, criteria.document)) {
            continue;
        }
        if (!CertificateSearch::matches(certificate, criteria.searchText)) {
            continue;
        }

        rows->append(row);
    }

    return true;
}

QString CertificateListRows::errorString() const
{
    return m_errorString;
}
