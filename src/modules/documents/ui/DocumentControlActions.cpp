#include "modules/documents/ui/DocumentControlActions.h"

#include "core/LookupItemRepository.h"
#include "core/VesselRepository.h"
#include "modules/documents/data/DocumentAppliesTo.h"
#include "modules/documents/data/DocumentControlWrites.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/ui/DocumentListsDialog.h"
#include "modules/documents/ui/DocumentPropertiesDialog.h"
#include "modules/documents/ui/DocumentReviewDialog.h"

#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>

#include <optional>

DocumentControlActions::DocumentControlActions(DocumentSpaceRepository& documents,
                                               DocumentControlWrites&   writes,
                                               DocumentAppliesTo&       appliesTo,
                                               LookupItemRepository&    lookups,
                                               VesselRepository& vessels, bool isOffice,
                                               QWidget* dialogParent)
    : QObject(dialogParent)
    , m_documents(documents)
    , m_writes(writes)
    , m_appliesTo(appliesTo)
    , m_lookups(lookups)
    , m_vessels(vessels)
    , m_isOffice(isOffice)
    , m_parent(dialogParent)
{
}

void DocumentControlActions::report(const QString& title, const QString& reason)
{
    QMessageBox::warning(m_parent, title, reason);
}

bool DocumentControlActions::showProperties(const QString& documentId)
{
    std::optional<DocumentSpace> document;
    if (!m_documents.findById(documentId, &document) || !document.has_value()) {
        return false;
    }

    // Whether the dialog can be saved at all. The same question the write
    // asks, asked once here so the dialog knows which buttons to show —
    // DocumentControlWrites asks it again for real (CLAUDE.md §3).
    bool editable = false;
    m_documents.mayEditLibrary(document->vesselId, &editable);
    // §3.5: an archived document is read-only, including its properties.
    editable = editable && !document->isArchived();

    DocumentControlWrites::Properties current;
    current.documentNumber       = document->documentNumber;
    current.ownerDepartmentId    = document->ownerDepartmentId;
    current.appliesTo            = document->appliesTo;
    current.reviewIntervalMonths = document->reviewIntervalMonths;

    // The ticked types and vessels, which live beside the document rather
    // than on it (§5).
    DocumentAppliesToSet set;
    if (!m_appliesTo.setFor(documentId, document->appliesTo, &set)) {
        report(tr("Could not read the properties"), m_appliesTo.errorString());
        return false;
    }
    current.typeIds   = set.typeIds;
    current.vesselIds = set.vesselIds;

    QList<LookupItem> departments;
    QList<LookupItem> vesselTypes;
    m_lookups.list(LookupList::documentDepartment(), &departments);
    m_lookups.list(LookupList::vesselType(), &vesselTypes);
    // The department this document already names is added back by the dialog
    // when it has been retired, so a retired entry is shown and kept (§4).

    QList<Vessel> vessels;
    if (!m_vessels.list(&vessels)) {
        report(tr("Could not read the fleet"), m_vessels.errorString());
        return false;
    }

    DocumentPropertiesDialog dialog(*document, current, departments, vesselTypes, vessels,
                                    editable, m_parent);
    if (dialog.exec() != QDialog::Accepted || !editable) {
        return false;
    }

    if (!m_writes.saveProperties(documentId, dialog.properties())) {
        report(tr("Could not save the properties"), m_writes.errorString());
        return false;
    }
    emit changed();
    return true;
}

bool DocumentControlActions::recordReview(const QString& documentId)
{
    std::optional<DocumentSpace> document;
    if (!m_documents.findById(documentId, &document) || !document.has_value()) {
        return false;
    }

    DocumentReviewDialog dialog(document->name, m_parent);
    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }

    if (!m_writes.recordReview(documentId, dialog.reviewedOn(), dialog.note())) {
        report(tr("Could not record the review"), m_writes.errorString());
        return false;
    }
    emit changed();
    return true;
}

bool DocumentControlActions::archive(const QString& documentId)
{
    std::optional<DocumentSpace> document;
    if (!m_documents.findById(documentId, &document) || !document.has_value()) {
        return false;
    }

    // §3.5: "Asks for a reason." Required, because "archived, no reason
    // given" is the line an auditor asks about — so it is better refused
    // than stored. The repository refuses an empty one as well.
    bool          accepted = false;
    const QString reason =
        QInputDialog::getText(
            m_parent, tr("Archive '%1'?").arg(document->name),
            tr("Why is this document no longer in use?\n\nIt will be kept with all its "
               "revisions, hidden from the tree unless 'Show archived' is ticked, and it "
               "cannot be changed until it is brought back."),
            QLineEdit::Normal, QString(), &accepted)
            .trimmed();
    if (!accepted) {
        return false;
    }
    if (reason.isEmpty()) {
        report(tr("Could not archive the document"),
               tr("Give a reason for archiving it. It is the record of why it went out of "
                  "use."));
        return false;
    }

    if (!m_writes.archive(documentId, reason)) {
        report(tr("Could not archive the document"), m_writes.errorString());
        return false;
    }
    emit changed();
    return true;
}

bool DocumentControlActions::unarchive(const QString& documentId)
{
    std::optional<DocumentSpace> document;
    if (!m_documents.findById(documentId, &document) || !document.has_value()) {
        return false;
    }

    if (QMessageBox::question(m_parent, tr("Bring '%1' back into use?").arg(document->name),
                              tr("It will be editable again and will show in the tree. The "
                                 "reason it was archived is kept as a record."))
        != QMessageBox::Yes) {
        return false;
    }

    if (!m_writes.unarchive(documentId)) {
        report(tr("Could not bring the document back"), m_writes.errorString());
        return false;
    }
    emit changed();
    return true;
}

void DocumentControlActions::showLists()
{
    DocumentListsDialog dialog(m_lookups, m_isOffice, m_parent);
    dialog.exec();
    // The lists are read again wherever they are offered, so there is nothing
    // to reload here — but a department that has just been renamed shows on
    // the register, which is what this tells the screen to re-read.
    emit changed();
}
