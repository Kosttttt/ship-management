#pragma once

#include "modules/documents/domain/DocumentAttachment.h"

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>

class QSqlDatabase;

// `document_attachment_version` — the versions of an attached file, and the
// bytes themselves (document-attachments-search-spec.md §1.3).
//
// Its own class beside DocumentAttachmentRepository, the same shape as
// DocumentPageMoves and DocumentPageRemovals beside DocumentPageRepository:
// one table's SQL in one file, and that file under the size guideline
// (CLAUDE.md §9).
//
// **Immutable.** There is no update here and never will be: uploading a new
// version writes another row, which is what lets Rev 2 of a page still hand
// out the form Rev 2 was published with.
//
// **No permission checks.** Every caller is DocumentAttachmentRepository or
// the restorer, each of which has already asked the page whether this write
// is allowed (§1.5). A second copy of that question is how two answers start
// to disagree.
class DocumentAttachmentVersions
{
public:
    DocumentAttachmentVersions(QSqlDatabase& database, const QString& nodeId);

    // Newest first — what Versions… shows, and what makes "the latest" the
    // first one rather than a search.
    bool list(const QString& attachmentId, QList<DocumentAttachmentVersion>* versions);

    bool find(const QString& versionId, std::optional<DocumentAttachmentVersion>* version);

    // The bytes of one version, for Open and Save as… Asked for one version
    // at a time and never carried in a list: ten attachments would be ten
    // files in memory to show ten names.
    bool data(const QString& versionId, QByteArray* data);

    // The next version of this file, numbered one past the highest there is.
    // Never a count of the rows, which would reuse a number if one were ever
    // removed — and two files calling themselves v2 is not something a
    // record survives.
    bool insertNext(const QString& attachmentId, const QString& fileName,
                    const QByteArray& data, const QString& mimeType, const QString& note,
                    QString* newId = nullptr);

    QString errorString() const;

private:
    QSqlDatabase& m_database;
    QString       m_nodeId;
    QString       m_errorString;
};
