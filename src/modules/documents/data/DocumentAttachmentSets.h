#pragma once

#include "modules/documents/domain/DocumentAttachment.h"

#include <QList>
#include <QString>

class QSqlDatabase;

// `document_page_revision_attachment` — which attachment versions each
// published page revision was issued with
// (document-attachments-search-spec.md §1.2, §1.3).
//
// This is the table that makes an attached form part of the published record
// rather than a file lying next to a page: the history of Rev 2 hands out
// Rev 2's form, and a comparison can say "v2 → v3".
//
// Split from DocumentAttachmentRepository along the seam the spec draws —
// that class owns the files and their versions, this one owns what a revision
// held — and the dependency runs one way only, from the files to the sets, so
// neither has to be told about the other twice.
//
// No permission checks: every caller is the attachment repository, the
// publisher or the restorer, each of which has already asked whether the
// write is allowed. A second copy of that question is how two answers start
// to disagree.
class DocumentAttachmentSets
{
public:
    DocumentAttachmentSets(QSqlDatabase& database, const QString& nodeId);

    // One line of a published set: enough to show it, compare it and fetch
    // it, without carrying the bytes.
    struct PublishedAttachment {
        QString attachmentId;
        QString versionId;
        QString name;
        int     sequence = 0;
    };

    // What that page revision was published with, by name.
    bool listForRevision(const QString&                pageRevisionId,
                         QList<PublishedAttachment>*   attachments);

    // Fills in each attachment's `published` version from the page's **latest**
    // published revision, which is what makes DocumentAttachment::change()
    // answerable without storing a flag.
    bool fillPublishedVersions(const QString& pageId, QList<DocumentAttachment>* attachments);

    // Whether this attachment has ever been part of a published revision.
    // Asked before a removal: a file that has never been published has no
    // revision for its removal to be recorded in.
    bool wasEverPublished(const QString& attachmentId, bool* everPublished);

    // Records the page's current attachment set against a revision that is
    // being published, and soft-deletes the files marked for removal.
    //
    // Called by the publisher **inside its transaction**, so the revision,
    // its attachment set, the cleared draft and the removals all land
    // together or not at all.
    bool publishWith(const QString& pageId, const QString& pageRevisionId);

    // One attachment's difference between two revisions, for Compare (§1.2).
    struct Change {
        QString name;

        // 0 when the file was not there: from 0 is "added", to 0 is
        // "removed", and anything else is "v2 → v3".
        int fromSequence = 0;
        int toSequence   = 0;
    };

    // Every attachment that differs between the two revisions, by name. An
    // empty list means the files were the same, which is what lets Compare
    // keep quiet about them.
    bool changesBetween(const QString& oldPageRevisionId, const QString& newPageRevisionId,
                        QList<Change>* changes);

    // The same differences read off a page's **draft** set instead of two
    // revisions — what "Compare with published" shows
    // (document-history-spec.md §4.1). Static and SQL-free: the answer is
    // already in the attachments the caller has.
    static QList<Change> changesInDraft(const QList<DocumentAttachment>& attachments);

    QString errorString() const;

private:
    // The page's latest published revision, or an empty string when it has
    // never been published.
    bool latestRevisionOf(const QString& pageId, QString* pageRevisionId);

    QSqlDatabase& m_database;
    QString       m_nodeId;
    QString       m_errorString;
};
