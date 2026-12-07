#include "modules/documents/DocumentReviewAlertProvider.h"

#include "modules/documents/data/DocumentLibraryScope.h"
#include "modules/documents/data/DocumentRegisterReader.h"
#include "modules/documents/domain/DocumentControl.h"

#include <QCoreApplication>
#include <QDate>
#include <QDebug>

DocumentReviewAlertProvider::DocumentReviewAlertProvider(
    DocumentLibraryScope& scope, DocumentRegisterReader& reader,
    const InstallationContext& installation)
    : m_scope(scope)
    , m_reader(reader)
    , m_installation(installation)
{
}

QList<VesselAttentionCount> DocumentReviewAlertProvider::attentionByVessel() const
{
    QList<VesselAttentionCount> results;

    QList<DocumentLibrary> libraries;
    if (!m_scope.libraries(&libraries)) {
        qWarning() << "Document alert provider could not read the libraries:"
                   << m_scope.errorString();
        return results;
    }

    // Read once for the whole sweep, so every library is judged against the
    // same day.
    const QDate today = QDate::currentDate();

    for (const DocumentLibrary& library : libraries) {
        QList<DocumentRegisterReader::Row> rows;

        // Archived documents are out of use, so they are not due for review
        // — withdrawing a manual is one of the ways a review is answered.
        if (!m_reader.rows(library.vesselId, /*includeArchived=*/false, today, &rows)) {
            qWarning() << "Document alert provider could not read" << library.name << ":"
                       << m_reader.errorString();
            continue;
        }

        int count = 0;
        for (const DocumentRegisterReader::Row& row : rows) {
            if (row.reviewUrgency == ReviewUrgency::Overdue
                || row.reviewUrgency == ReviewUrgency::DueSoon) {
                ++count;
            }
        }

        if (count > 0) {
            // step4-followups-spec.md §6: "the panel … lists the Company
            // library as its own row". The drop-down calls it "Company",
            // which reads as a vessel name in a list of vessels, so the row
            // says what it is: Company library.
            const QString name =
                library.vesselId.isEmpty()
                    ? QCoreApplication::translate("DocumentReviewAlertProvider",
                                                  "Company library")
                    : library.name;
            results.append({library.vesselId, name, count});
        }
    }

    // The order DocumentLibraryScope::libraries() gives: Company first, then
    // the vessels by name, which is the order the Library drop-down lists
    // them in.
    return results;
}

// step4-followups-spec.md §6. Written out rather than with Qt's %n form,
// which needs a translation file to resolve; this project ships none yet.
QString DocumentReviewAlertProvider::itemNoun(int count) const
{
    return count == 1
               ? QCoreApplication::translate("DocumentReviewAlertProvider",
                                             "1 document review")
               : QCoreApplication::translate("DocumentReviewAlertProvider",
                                             "%1 document reviews")
                     .arg(count);
}
