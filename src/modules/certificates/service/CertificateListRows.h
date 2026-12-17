#pragma once

#include "modules/certificates/domain/Certificate.h"
#include "modules/certificates/domain/CertificateState.h"
#include "modules/certificates/service/CertificateListCriteria.h"

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>

class AppSettingRepository;
class CertificateAttachmentRepository;
class CertificateExtensionRepository;
class CertificateRepository;
class EndorsementRepository;

// One vessel's certificates, each with its computed state, ready to be drawn.
//
// Split out of CertificateListWidget::reload() for size
// (housekeeping-round-spec §3.2) — but into the service layer rather than
// into another ui/ helper, because that is where this work belonged all
// along. CLAUDE.md §4 rule 3: the UI layer contains no business rules. A
// widget may format and display a value; it may not decide what the value
// should be. Reading the alert thresholds, turning a core AppSetting into
// this module's AlertThresholds, looking up each certificate's endorsements
// and active extension, running computeCertificateState() and dropping the
// rows a filter excludes are all decisions about what the values are.
//
// **CertificateAlertProvider now counts through this class**
// (certificate-updates-spec.md §3). It used to do the same gathering again
// for the sidebar badge, over the whole fleet instead of one vessel, and the
// comments in both places noted that the two had to agree or the badge and
// the list would disagree about the same certificate. The roadmap carried
// "badge and list share one calculation" as debt, left alone because joining
// them "could change what the badge counts". §3 changes what the badge counts
// on purpose, so this was the moment: the provider calls build() once per
// vessel and counts the rows it gets back, which makes the badge and the ⚠
// filter the same number by construction rather than by inspection.
class CertificateListRows
{
public:
    CertificateListRows(CertificateRepository&           repository,
                        EndorsementRepository&           endorsements,
                        CertificateExtensionRepository&  extensions,
                        CertificateAttachmentRepository& attachments,
                        AppSettingRepository&            appSettings);

    // One row of the list: the certificate, what was computed about it, and
    // what its document says. A single list of these rather than parallel
    // lists, so a row's parts cannot come apart.
    struct Row {
        Certificate      certificate;
        CertificateState state;

        // certificate-updates-spec.md §2 and §5. Read for the whole vessel in
        // one query and carried here, rather than asked per row as the
        // renderer used to: the Document filter, the paperclip and the
        // "Attached" column are three questions about the same fact, and
        // three lookups per certificate is three chances to disagree.
        bool      hasDocument = false;

        // The UTC instant the document was attached, invalid when there is
        // none. Converted to a local date only for display (§5).
        QDateTime attachedAt;
    };

    // What one tab of the category bar has to show
    // (certificate-category-tabs-spec §4).
    struct CategoryTally {
        // Unset is the "All" entry — not a category, every category. The
        // same pun the `category` criterion uses, and the only value that can
        // never belong to a stored certificate.
        CertificateCategory category = CertificateCategory::Unset;

        // How many certificates this category holds on this vessel.
        //
        // **It does not follow the filters** (certificate-updates-spec.md
        // §2): "the category tab counts and red dots do not change with
        // search or filters". Before this round it followed the attention
        // checkbox, which was the only filter there was. With a search box
        // and two drop-downs the counts would have jumped about on every
        // keystroke, and a tab is a place to go rather than a result — the
        // screen says what the filters left in "Showing 12 of 87" instead.
        int count = 0;

        // Whether this category holds anything needing attention on this
        // vessel — what marks a tab.
        //
        // Red follows the vessel, not the filters: the whole point is to see
        // a problem in a category you are not looking at.
        bool needsAttention = false;
    };

    // The tab bar's entries in display order: All first, then the four real
    // categories in the order the program already uses.
    //
    // build() fills its tallies in exactly this order, so the widget can put
    // them against its tabs without matching on the category.
    static QList<CertificateCategory> categoryOrder();

    // `today` is a parameter, never QDate::currentDate() inside here, for the
    // same reason computeCertificateState() takes one: every rule stays
    // testable, and one reload uses one date for every row.
    //
    // `tallies` comes back with one entry per categoryOrder() entry, counted
    // in the same pass as the rows — which is the point of it being here and
    // not in the widget: numbers worked out separately from the rows they
    // describe are numbers that will eventually disagree with them.
    //
    // Returns false only when the certificate list itself could not be read —
    // the one failure the screen reports to the user. Unreadable endorsements,
    // extensions or attachments are warned about and treated as absent,
    // because a row showing the certificate's own dates beats a screen with a
    // hole in it.
    bool build(const QString& vesselId, const CertificateListCriteria& criteria, QDate today,
               QList<Row>* rows, QList<CategoryTally>* tallies);

    QString errorString() const;

private:
    // The thresholds, translated from the core AppSetting row. A failed read
    // leaves the hardcoded defaults in place.
    AlertThresholds thresholds();

    CertificateRepository&           m_repository;
    EndorsementRepository&           m_endorsements;
    CertificateExtensionRepository&  m_extensions;
    CertificateAttachmentRepository& m_attachments;
    AppSettingRepository&            m_appSettings;
    QString                          m_errorString;
};
