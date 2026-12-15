#include "modules/documents/ui/DocumentHistoryActions.h"

#include "modules/documents/data/DocumentAttachmentRepository.h"
#include "modules/documents/data/DocumentAttachmentSets.h"
#include "modules/documents/data/DocumentHistoryReader.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/service/DocumentPageStatus.h"
#include "modules/documents/service/DocumentDraftSnapshots.h"
#include "modules/documents/ui/DocumentHistoryDialog.h"
#include "modules/documents/ui/DocumentRevisionDialog.h"
#include "modules/documents/ui/DocumentRevisionsDialog.h"

#include <QCoreApplication>
#include <QMessageBox>

#include <optional>

namespace {

// tr() without being a QObject.
QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentHistoryActions", text);
}

} // namespace

DocumentHistoryActions::DocumentHistoryActions(DocumentPageRepository& pages,
                                               DocumentRevisionStore&  revisions,
                                               DocumentHistoryReader&  history,
                                               DocumentRestorer&       restorer,
                                               DocumentImageStore&           images,
                                               DocumentAttachmentRepository& attachments,
                                               DocumentAttachmentSets&       sets,
                                               DocumentPageStatus&           status,
                                               DocumentDraftSnapshots&       snapshots,
                                               QWidget*                      dialogParent)
    : m_pages(pages)
    , m_revisions(revisions)
    , m_history(history)
    , m_restorer(restorer)
    , m_images(images)
    , m_attachments(attachments)
    , m_sets(sets)
    , m_status(status)
    , m_snapshots(snapshots)
    , m_parent(dialogParent)
{
}

bool DocumentHistoryActions::showHistory(const DocumentPageState& state,
                                         const DocumentSpace& space, const QString& pageTitle,
                                         bool editable)
{
    if (state.page.id.isEmpty()) {
        return false;
    }

    // **A page with no revision may still have something to show**
    // (documents-polish-before-import-spec.md §1): earlier copies of its
    // draft. That is in fact where losing text hurt most — a section being
    // written for the first time has no published version to fall back on
    // — so refusing to open History there would hide the one thing that
    // could give the writing back.
    QList<DocumentDraftSnapshot> earlier;
    if (!m_snapshots.listFor(state.page.id, &earlier)) {
        QMessageBox::warning(m_parent, translated("Could not read the history"),
                             m_snapshots.errorString());
        return false;
    }

    if (!state.hasPublished && earlier.isEmpty()) {
        // Nothing published and nothing kept: said plainly rather than
        // shown as two empty tables.
        QMessageBox::information(
            m_parent, translated("No history yet"),
            translated("This %1 has never been published, so it has no revisions. "
                       "Publishing it is what makes its first one.")
                .arg(DocumentWords::child(space.kind)));
        return false;
    }

    auto* dialog =
        new DocumentHistoryDialog(m_history, m_restorer, m_images, m_sets, m_snapshots,
                                  m_pages, m_parent);
    if (!dialog->showFor(state.page, pageTitle, space.isManual(), editable)) {
        QMessageBox::warning(m_parent, translated("Could not read the history"),
                             dialog->errorString());
        dialog->deleteLater();
        return false;
    }

    dialog->exec();
    const bool restored = dialog->didRestore();
    dialog->deleteLater();
    return restored;
}

void DocumentHistoryActions::showRevisions(const DocumentSpace& space)
{
    if (space.id.isEmpty() || !space.isManual()) {
        return;
    }

    auto* dialog = new DocumentRevisionsDialog(m_history, m_images, m_sets, m_parent);
    if (!dialog->showFor(space)) {
        QMessageBox::warning(m_parent, translated("Could not read the revisions"),
                             dialog->errorString());
        dialog->deleteLater();
        return;
    }
    dialog->exec();
    dialog->deleteLater();
}

DocumentRevisionDialog* DocumentHistoryActions::draftComparisonFor(const QString& pageId,
                                                                   QString*       whyNot)
{
    whyNot->clear();

    std::optional<DocumentPage> page;
    if (!m_pages.findById(pageId, &page)) {
        *whyNot = m_pages.errorString();
        return nullptr;
    }
    if (!page.has_value()) {
        *whyNot = translated("That %1 is no longer there.").arg(DocumentWords::child(m_kind));
        return nullptr;
    }

    // Its text **or** its files. Asking hasDraft() here is what made Compare
    // do nothing at all on a page whose only change was an attached form
    // (documents-layout-spec.md §1.2).
    bool changed = false;
    if (!m_status.hasUnpublishedChanges(*page, &changed)) {
        *whyNot = m_status.errorString();
        return nullptr;
    }
    if (!changed) {
        *whyNot = translated("This %1 has no unpublished changes, so there is nothing to "
                             "compare it with.")
                      .arg(DocumentWords::child(m_kind));
        return nullptr;
    }

    std::optional<DocumentPageRevision> published;
    if (!m_revisions.latestPageRevision(pageId, &published)) {
        *whyNot = m_revisions.errorString();
        return nullptr;
    }
    if (!published.has_value()) {
        // A page that has never been published has nothing to compare
        // against: the whole of it is new.
        *whyNot =
            translated("This %1 has not been published yet, so everything on it is new.")
                .arg(DocumentWords::child(m_kind));
        return nullptr;
    }

    // The draft's files against the published ones, under the legend (§1.2).
    QList<DocumentAttachment> attachments;
    if (!m_attachments.listForPage(pageId, &attachments)) {
        *whyNot = m_attachments.errorString();
        return nullptr;
    }

    // §1.3: with no text draft, the published text is compared with itself —
    // so the page reads normally with no marks on it — and the legend says
    // "Text unchanged" next to what did change about the files.
    const bool    textUnchanged = !page->hasDraft();
    const QString draftTitle    = textUnchanged ? published->title : page->draftTitle;
    const QString draftContent  = textUnchanged ? published->content : page->draftContent;

    return DocumentRevisionDialog::compareWithDraft(
        *published, draftTitle, draftContent, m_images, m_parent,
        DocumentAttachmentSets::changesInDraft(attachments), textUnchanged);
}

void DocumentHistoryActions::compareDraftWithPublished(const QString& pageId)
{
    if (pageId.isEmpty()) {
        return; // no page selected, so no button to have pressed
    }

    QString                 whyNot;
    DocumentRevisionDialog* dialog = draftComparisonFor(pageId, &whyNot);
    if (dialog == nullptr) {
        // §1.3: nothing in this module fails silently. Every reason for
        // there being nothing to compare is worth a sentence — a button that
        // does nothing when pressed is the bug this round is about.
        QMessageBox::information(m_parent, translated("Nothing to compare"), whyNot);
        return;
    }

    dialog->exec();
    dialog->deleteLater();
}
