#pragma once

#include "modules/documents/domain/DocumentDraftSnapshot.h"

#include <QList>
#include <QSet>
#include <QString>

class DocumentDraftSnapshotRepository;
class DocumentPageRepository;

// **When an earlier copy of a draft is worth keeping**
// (documents-polish-before-import-spec.md §1). The repository stores one;
// this decides whether there is one to store (CLAUDE.md §4 rule 2 and 3).
//
// The text a snapshot preserves is always **what is in the database now** —
// which is exactly the draft as it was before whatever is about to happen.
// That is why nothing here has to remember the editor's contents: until the
// next write lands, the previous draft is still the stored one.
//
// **An editing session** is one page, open. It starts when the page is
// opened and ends when it is left, and the snapshot taken at its first save
// is the one that answers "I pasted over my section and clicked away".
// Without the session, every autosave would keep a copy and five of them
// would cover the last fifteen seconds of typing instead of the state the
// reader started from.
class DocumentDraftSnapshots
{
public:
    DocumentDraftSnapshots(DocumentPageRepository&          pages,
                           DocumentDraftSnapshotRepository& snapshots);

    // A page was opened. The next save of it is that session's first.
    void startSession(const QString& pageId);

    // A page was left. Nothing to write — the first save of the next session
    // will snapshot again.
    void endSession(const QString& pageId);

    // Called immediately **before** a draft is written. Keeps the stored
    // draft if this is the session's first save, and does nothing otherwise.
    // False only on a database failure; nothing kept is a success.
    bool beforeSave(const QString& pageId);

    // Called immediately before discarding, restoring or an import that
    // overwrites a whole section. Always keeps the stored draft, subject to
    // the two skip rules below.
    bool take(const QString& pageId, DraftSnapshotReason reason);

    // Newest first.
    bool listFor(const QString& pageId, QList<DocumentDraftSnapshot>* snapshots);

    QString errorString() const;

private:
    // §1: "No snapshot when the draft is empty (nothing to keep) or
    // identical to the newest snapshot." Reads the page, applies both, and
    // writes if there is anything to write. Empty means **no content**: see
    // the reason in the implementation.
    bool keepStoredDraft(const QString& pageId, DraftSnapshotReason reason);

    DocumentPageRepository&          m_pages;
    DocumentDraftSnapshotRepository& m_snapshots;

    // The pages whose session has already kept its "before editing" copy.
    // Cleared for a page when it is left, so reopening it starts a session
    // of its own.
    QSet<QString> m_keptThisSession;

    QString m_errorString;
};
