#pragma once

#include "modules/documents/domain/DocumentAttachment.h"

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>

class DocumentAttachmentSets;
class DocumentAttachmentVersions;
class DocumentPageRepository;
class QSqlDatabase;

// `document_attachment` — the files on a page
// (document-attachments-search-spec.md §1.3).
//
// **Every write asks the page first**, which asks its space: on a vessel a
// company space is read-only for attachments exactly as it is for text
// (§1.5), and that rule already has one implementation in
// DocumentPageRepository. This holds a reference to it and asks, rather than
// keeping a second copy of §4.3 that could disagree with it.
//
// Three classes, one table each, the same shape step 1 settled on for pages:
// the versions and their bytes are DocumentAttachmentVersions, taking a file
// out is DocumentAttachmentRemovals, and which versions a published revision
// was issued with is DocumentAttachmentSets.
class DocumentAttachmentRepository
{
public:
    // `nodeId` goes into origin_node, because these rows are part of what a
    // package carries to a vessel in step 6. The installation's real node id,
    // rather than the literal "LOCAL" that document_page settles for: for a
    // table written now, the right value costs nothing.
    DocumentAttachmentRepository(QSqlDatabase& database, DocumentPageRepository& pages,
                                 DocumentAttachmentSets&     sets,
                                 DocumentAttachmentVersions& versions, const QString& nodeId);

    // The page's files as an editor sees them: the draft set, each with its
    // newest version and the version the latest published revision holds, so
    // the list can mark *new*, *new version* and *to be removed* (§1.2).
    //
    // Empty for a page this installation cannot see.
    bool listForPage(const QString& pageId, QList<DocumentAttachment>* attachments);

    bool findById(const QString& attachmentId, std::optional<DocumentAttachment>* attachment);

    // Whether anything about this page's files is unpublished (§1.2) — which
    // is what puts the page in Publish revision… and shows its
    // unpublished-changes bar even when its text is untouched.
    //
    // The rule itself is DocumentAttachment::change(), in the domain; this
    // asks it of every file on the page so nobody above has to.
    bool pageHasUnpublishedChanges(const QString& pageId, bool* changed);

    // §1.5's write rule for one attachment, and the page it is on. Public
    // because DocumentAttachmentRemovals asks it before every removal — one
    // implementation, consulted rather than copied.
    bool mayWrite(const QString& attachmentId, QString* why, QString* pageId = nullptr);

    // Attaches a file as v1 of a new attachment.
    //
    // The size rule is checked **before anything is written** (§1.3), so a
    // refused file leaves no row, no blob and no half-made attachment.
    bool add(const QString& pageId, const QString& fileName, const QString& description,
             const QByteArray& data, const QString& mimeType, QString* newId = nullptr);

    // Another version of a file that is already there. The page then has
    // unpublished changes until it is published (§1.2).
    bool addVersion(const QString& attachmentId, const QString& fileName,
                    const QByteArray& data, const QString& mimeType, const QString& note,
                    QString* newVersionId = nullptr);

    // The same, for a caller that is **already inside a transaction of its
    // own** — the restorer, which puts a whole attachment set back and must
    // do all of it or none.
    //
    // Separate rather than clever: SQLite has no nested transactions (see
    // TransactionScope), so a method that opened one unconditionally would
    // simply fail inside somebody else's, and one that guessed whether it was
    // already in one would be guessing.
    bool addVersionInTransaction(const QString& attachmentId, const QString& fileName,
                                 const QByteArray& data, const QString& mimeType,
                                 const QString& note, QString* newVersionId = nullptr);

    // Bumps updated_at / revision on the attachment row. Public for
    // DocumentAttachmentRemovals, which writes the row beside it.
    bool touch(const QString& attachmentId);

    QString errorString() const;

private:
    QSqlDatabase&               m_database;
    DocumentPageRepository&     m_pages;
    DocumentAttachmentSets&     m_sets;
    DocumentAttachmentVersions& m_versions;
    QString                     m_nodeId;
    QString                     m_errorString;
};
