#include "modules/documents/ui/DocumentTreeActions.h"

#include "core/LookupItemRepository.h"
#include "modules/documents/data/DocumentPageMoves.h"
#include "modules/documents/data/DocumentPageRemovals.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentRevisionStore.h"
#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/service/DocumentPublisher.h"
#include "modules/documents/ui/DocumentPublishDialog.h"

#include <QCoreApplication>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>

#include <optional>

namespace {

// tr() without being a QObject.
QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentTreeActions", text);
}

} // namespace

DocumentTreeActions::DocumentTreeActions(DocumentPageRepository& pages, DocumentPageMoves& moves,
                                         DocumentPageRemovals&  removals,
                                         DocumentRevisionStore& revisions,
                                         DocumentPublisher&    publisher,
                                         LookupItemRepository& lookups, QWidget* dialogParent,
                                         std::function<void(const QString&)> onCompare)
    : m_pages(pages)
    , m_moves(moves)
    , m_removals(removals)
    , m_revisions(revisions)
    , m_publisher(publisher)
    , m_lookups(lookups)
    , m_parent(dialogParent)
    , m_onCompare(std::move(onCompare))
{
}

// **The word comes from `space`, not from m_kind**
// (documents-editor-fixes-spec.md §3.2). This is the one method here that
// is handed the document it is working on, so it need not depend on
// anyone having called setDocumentKind() first — and that dependency is
// exactly what went wrong: the kind was set only when a *right-click
// menu* was opened, so pressing "+ Add section" under a Manual, which
// opens no menu, asked in a window titled "New Page".
//
// An argument cannot go stale the way a remembered value can. Where a
// method below has no document to hand, m_kind is still the only way.
bool DocumentTreeActions::createPage(const DocumentSpace& space, const QString& parentId,
                                     QString* newPageId)
{
    bool          accepted = false;
    const QString title =
        QInputDialog::getText(m_parent,
                              translated("New %1")
                                  .arg(DocumentWords::childCapitalised(space.kind)),
                              translated("Title:"), QLineEdit::Normal, QString(),
                              &accepted);
    if (!accepted || title.trimmed().isEmpty()) {
        return false;
    }

    if (!m_pages.create(space.id, parentId, title, newPageId)) {
        QMessageBox::warning(
            m_parent,
            translated("Could not create the %1").arg(DocumentWords::child(space.kind)),
            m_pages.errorString());
        return false;
    }
    return true;
}

bool DocumentTreeActions::moveTo(const QString& pageId, const QList<DocumentPage>& pages,
                                 const QHash<QString, QString>& titles)
{
    if (pageId.isEmpty()) {
        return false;
    }

    // Every other page of this space, plus the top of the tree. A page
    // cannot be moved under itself or its own child; the repository refuses
    // that, and offering it here would be offering a mistake.
    QStringList labels{translated("(top of the tree)")};
    QStringList ids{QString()};
    for (const DocumentPage& page : pages) {
        if (page.id == pageId) {
            continue;
        }
        labels.append(titles.value(page.id));
        ids.append(page.id);
    }

    bool          accepted = false;
    const QString chosen =
        QInputDialog::getItem(m_parent, translated("Move %1").arg(DocumentWords::child(m_kind)), translated("New parent:"),
                              labels, 0, false, &accepted);
    if (!accepted) {
        return false;
    }

    const int index = labels.indexOf(chosen);
    if (index < 0) {
        return false;
    }
    if (!m_moves.moveTo(pageId, ids.at(index))) {
        QMessageBox::warning(m_parent, translated("Could not move the %1").arg(DocumentWords::child(m_kind)),
                             m_moves.errorString());
        return false;
    }
    return true;
}

bool DocumentTreeActions::undoWithdraw(const QString& pageId)
{
    if (pageId.isEmpty()) {
        return false;
    }
    if (!m_removals.setWithdrawPending(pageId, false)) {
        QMessageBox::warning(m_parent, translated("Could not undo the withdrawal"),
                             m_removals.errorString());
        return false;
    }
    return true;
}

bool DocumentTreeActions::deleteOrWithdraw(const DocumentSpace& space, const QString& pageId,
                                           const QString& title)
{
    if (pageId.isEmpty()) {
        return false;
    }

    std::optional<DocumentPageRevision> published;
    if (!m_revisions.latestPageRevision(pageId, &published)) {
        QMessageBox::warning(m_parent, translated("Could not read the %1").arg(DocumentWords::child(m_kind)),
                             m_revisions.errorString());
        return false;
    }

    int descendants = 0;
    m_removals.countDescendants(pageId, &descendants);

    // §6.3, the three cases. A published page of a manual is not deleted at
    // all: it is marked for withdrawal, because removing a section is a
    // change to the manual and belongs in a revision like any other.
    if (published.has_value() && space.isManual()) {
        QMessageBox confirm(m_parent);
        confirm.setIcon(QMessageBox::Question);
        confirm.setWindowTitle(translated("Withdraw %1?").arg(DocumentWords::child(m_kind)));
        confirm.setText(translated("Mark '%1' to be withdrawn?").arg(title));
        confirm.setInformativeText(translated(
            "It stays in the manual, struck through, until the next revision is published. "
            "That revision will list it as withdrawn.\n\nYou can undo this until then."));
        confirm.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        confirm.setDefaultButton(QMessageBox::No);
        if (confirm.exec() != QMessageBox::Yes) {
            return false;
        }
        if (!m_removals.setWithdrawPending(pageId, true)) {
            QMessageBox::warning(m_parent, translated("Could not mark the %1").arg(DocumentWords::child(m_kind)),
                                 m_removals.errorString());
            return false;
        }
        return true;
    }

    if (published.has_value() || descendants > 0) {
        QMessageBox confirm(m_parent);
        confirm.setIcon(QMessageBox::Question);
        confirm.setWindowTitle(translated("Delete %1?").arg(DocumentWords::child(m_kind)));
        confirm.setText(translated("Delete '%1'?").arg(title));
        confirm.setInformativeText(
            descendants > 0
                // §3.2, and DocumentWords' own warning about %n: with no
                // translation file loaded Qt renders the plural form
                // literally, so this read "Its 3 page(s) beneath it".
                ? translated("Its %1 beneath it go with it. Nothing is destroyed — deleted "
                             "%2 and their revisions stay in the database.")
                      .arg(DocumentWords::childCount(m_kind, descendants),
                           DocumentWords::childPlural(m_kind))
                : translated("Nothing is destroyed — a deleted %1 and its revisions stay in "
                             "the database.")
                      .arg(DocumentWords::child(m_kind)));
        confirm.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        confirm.setDefaultButton(QMessageBox::No);
        if (confirm.exec() != QMessageBox::Yes) {
            return false;
        }
    }

    // A never-published page with nothing beneath it goes straight away
    // (§6.3): there is nothing to lose and nothing to warn about.
    if (!m_removals.softDeleteWithDescendants(pageId, nullptr)) {
        QMessageBox::warning(m_parent, translated("Could not delete the %1").arg(DocumentWords::child(m_kind)),
                             m_removals.errorString());
        return false;
    }
    return true;
}

bool DocumentTreeActions::publishManual(const DocumentSpace& space)
{
    if (space.id.isEmpty() || !space.isManual()) {
        return false;
    }

    QList<DocumentPublisher::PendingChange> changes;
    if (!m_publisher.pendingChanges(space.id, &changes)) {
        QMessageBox::warning(m_parent, translated("Could not work out what changed"),
                             m_publisher.errorString());
        return false;
    }
    if (changes.isEmpty()) {
        QMessageBox::information(m_parent, translated("Nothing to publish"),
                                 translated("No %1 has changed since the last revision.")
                                     .arg(DocumentWords::child(space.kind)));
        return false;
    }

    int next = 0;
    m_revisions.nextSpaceNumber(space.id, &next);

    // The change types §3.2 asks for, without the retired ones (§4).
    QList<LookupItem> changeTypes;
    m_lookups.list(LookupList::documentChangeType(), &changeTypes);

    DocumentPublishDialog* dialog =
        DocumentPublishDialog::forManual(space.name, next, changeTypes, changes, m_parent);

    // §4.1's Compare, against each listed page. The dialog is the context
    // object, so the connection dies with it — this class is not a QObject
    // and has nothing of its own to tie it to.
    if (m_onCompare) {
        QObject::connect(dialog, &DocumentPublishDialog::compareRequested, dialog,
                         [this](const QString& pageId) { m_onCompare(pageId); });
    }

    const int                     answer  = dialog->exec();
    const QString                 note    = dialog->note();
    const DocumentRevisionControl control = dialog->control();
    dialog->deleteLater();

    if (answer != QDialog::Accepted) {
        return false;
    }

    if (!m_publisher.publishManual(space.id, note, control, nullptr)) {
        QMessageBox::warning(m_parent, translated("Could not publish the revision"),
                             m_publisher.errorString());
        return false;
    }
    return true;
}
