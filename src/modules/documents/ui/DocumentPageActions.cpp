#include "modules/documents/ui/DocumentPageActions.h"

#include "core/LookupItemRepository.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/service/DocumentDraftSnapshots.h"
#include "modules/documents/service/DocumentPublisher.h"
#include "modules/documents/ui/DocumentPublishDialog.h"

#include <QCoreApplication>
#include <QDebug>
#include <QMessageBox>

#include <optional>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentPageActions", text);
}

} // namespace

DocumentPageActions::DocumentPageActions(DocumentPageRepository& pages,
                                         DocumentRevisionStore&  revisions,
                                         DocumentPublisher&    publisher,
                                         LookupItemRepository&   lookups,
                                         DocumentDraftSnapshots& snapshots,
                                         QWidget*                dialogParent)
    : m_pages(pages)
    , m_revisions(revisions)
    , m_publisher(publisher)
    , m_lookups(lookups)
    , m_snapshots(snapshots)
    , m_parent(dialogParent)
{
}

void DocumentPageActions::startEditingSession(const QString& pageId)
{
    m_snapshots.startSession(pageId);
}

void DocumentPageActions::endEditingSession(const QString& pageId)
{
    m_snapshots.endSession(pageId);
}

bool DocumentPageActions::saveDraft(const QString& pageId, const QString& title,
                                    const QString& content)
{
    if (pageId.isEmpty()) {
        return false;
    }
    keepAnEarlierCopy(pageId, /*beforeSaving=*/true);

    if (!m_pages.saveDraft(pageId, title, content)) {
        QMessageBox::warning(m_parent, translated("Could not save the %1").arg(DocumentWords::child(m_kind)),
                             m_pages.errorString());
        return false;
    }
    return true;
}

bool DocumentPageActions::saveDraftQuietly(const QString& pageId, const QString& title,
                                           const QString& content, QString* error)
{
    if (pageId.isEmpty()) {
        *error = translated("no %1 is open").arg(DocumentWords::child(m_kind));
        return false;
    }
    keepAnEarlierCopy(pageId, /*beforeSaving=*/true);

    if (!m_pages.saveDraft(pageId, title, content)) {
        *error = m_pages.errorString();
        return false;
    }
    error->clear();
    return true;
}

// **Before anything overwrites the draft** (documents-polish-before-import
// -spec.md §1). The stored draft is still the earlier text at this moment,
// which is what makes one call here enough.
//
// A failure is logged and swallowed rather than stopping the write. Losing
// the reader's new text because an *old* copy could not be filed would be
// the worse of the two outcomes by a long way, and the save that follows
// reports its own failure properly.
void DocumentPageActions::keepAnEarlierCopy(const QString& pageId, bool beforeSaving)
{
    const bool kept = beforeSaving
                          ? m_snapshots.beforeSave(pageId)
                          : m_snapshots.take(pageId, DraftSnapshotReason::BeforeDiscarding);
    if (!kept) {
        qWarning() << "could not keep an earlier copy of the draft:"
                   << m_snapshots.errorString();
    }
}

bool DocumentPageActions::discardDraft(const QString& pageId)
{
    if (pageId.isEmpty()) {
        return false;
    }

    QMessageBox confirm(m_parent);
    confirm.setIcon(QMessageBox::Question);
    confirm.setWindowTitle(translated("Discard draft?"));
    confirm.setText(translated("Throw away the unpublished changes to this %1?")
                           .arg(DocumentWords::child(m_kind)));
    // §1: no longer "cannot be undone" — a copy of the draft is kept
    // below, and History offers it back. Saying otherwise would frighten
    // the reader out of an action that is now safe.
    confirm.setInformativeText(
        translated("The %1 goes back to its published version. An earlier copy of the"
                   " draft is kept under History.")
            .arg(DocumentWords::child(m_kind)));
    confirm.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    confirm.setDefaultButton(QMessageBox::No);

    if (confirm.exec() != QMessageBox::Yes) {
        return false;
    }

    keepAnEarlierCopy(pageId, /*beforeSaving=*/false);

    if (!m_pages.clearDraft(pageId)) {
        QMessageBox::warning(m_parent, translated("Could not discard the draft"),
                             m_pages.errorString());
        return false;
    }
    return true;
}

bool DocumentPageActions::publishPage(const QString& pageId)
{
    if (pageId.isEmpty()) {
        return false;
    }

    std::optional<DocumentPage> page;
    if (!m_pages.findById(pageId, &page) || !page.has_value()) {
        return false;
    }

    int next = 0;
    m_revisions.nextPageNumber(pageId, &next);

    // The change types §3.2 asks for, without the retired ones: a retired
    // entry stays on the revisions that already name it and is not offered
    // for a new choice (§4).
    QList<LookupItem> changeTypes;
    m_lookups.list(LookupList::documentChangeType(), &changeTypes);

    DocumentPublishDialog* dialog =
        DocumentPublishDialog::forPage(page->draftTitle, next, changeTypes, m_parent);
    const int                     answer  = dialog->exec();
    const QString                 note    = dialog->note();
    const DocumentRevisionControl control = dialog->control();
    dialog->deleteLater();

    if (answer != QDialog::Accepted) {
        return false;
    }

    if (!m_publisher.publishPage(pageId, note, control)) {
        QMessageBox::warning(m_parent, translated("Could not publish the %1").arg(DocumentWords::child(m_kind)),
                             m_publisher.errorString());
        return false;
    }
    return true;
}
