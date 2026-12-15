#pragma once

#include "modules/documents/domain/DocumentDraftSnapshot.h"

#include <QList>
#include <QString>

class QSqlDatabase;

// Reads and writes `document_page_draft_snapshot`
// (documents-polish-before-import-spec.md §1). The only file holding SQL for
// that table (CLAUDE.md §4 rule 2).
//
// It keeps no rules beyond storage: *when* a snapshot is worth taking is
// DocumentDraftSnapshots' answer, in the service layer. This class stores
// one, lists them newest first, and keeps the buffer from growing.
class DocumentDraftSnapshotRepository
{
public:
    // §1: "Keep the newest 5 per page". Here rather than in the service
    // because it is the delete this class carries out.
    static constexpr int kKeepPerPage = 5;

    DocumentDraftSnapshotRepository(QSqlDatabase& database, const QString& nodeId);

    // Writes one, then removes any beyond the newest kKeepPerPage for that
    // page. Takes the text it is given rather than reading the page itself:
    // the caller is the one that knows which moment it is preserving.
    bool insert(const QString& pageId, const QString& title, const QString& content,
                DraftSnapshotReason reason, QString* newId = nullptr);

    // Newest first, which is the order History shows them in.
    bool listFor(const QString& pageId, QList<DocumentDraftSnapshot>* snapshots);

    // The newest, or nothing. Used to skip a snapshot identical to the one
    // already kept.
    bool newestFor(const QString& pageId, bool* found, DocumentDraftSnapshot* snapshot);

    bool findById(const QString& id, bool* found, DocumentDraftSnapshot* snapshot);

    QString errorString() const;

private:
    // **A real DELETE, and the only one in this program** (CLAUDE.md §6.4).
    // Snapshots are local working copies, never synchronised and never part
    // of a package, so there is nothing for a soft delete to replicate — and
    // a rolling buffer of five that in fact grew forever would help nobody.
    // The exception is named in CLAUDE.md §6.4 with its reason.
    bool deleteOldestBeyondLimit(const QString& pageId);

    QSqlDatabase& m_database;

    // 'OFFICE' or 'VESSEL-<IMO>', for origin_node (CLAUDE.md §6.5).
    QString m_nodeId;

    QString m_errorString;
};
