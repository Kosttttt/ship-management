#pragma once

#include "modules/documents/domain/DocumentFileVersion.h"

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>

class QSqlDatabase;

// `document_file_version` — the versions of a File document, and the bytes
// themselves (document-library-spec.md §2, §3).
//
// The same shape as DocumentAttachmentVersions, deliberately: it is the same
// kind of thing, and §3 asks for the attachment file storage to be reused
// rather than a second mechanism invented. What differs is where a version
// hangs — a File document has no pages, so it hangs off the document — and
// the `label` the office writes on an approved revision.
//
// **Immutable.** There is no update here and never will be: uploading a new
// version writes another row, which is what lets Rev 2 of an approved plan
// still hand out the file Rev 2 was approved with.
//
// **No permission checks.** Every caller has already asked the document's
// library whether this write is allowed (§4). A second copy of that question
// is how two answers start to disagree.
class DocumentFileVersions
{
public:
    DocumentFileVersions(QSqlDatabase& database, const QString& nodeId);

    // Newest first, so "the latest" is the first one rather than a search.
    // `publishedAs` is filled in from the revision that names each version,
    // which is what makes the list say which one is current (§5).
    bool list(const QString& spaceId, QList<DocumentFileVersion>* versions);

    bool find(const QString& versionId, std::optional<DocumentFileVersion>* version);

    // The bytes of one version, for Open and Save as… Asked for one version
    // at a time and never carried in a list: twelve versions of a drawing
    // would be twelve files in memory to show twelve dates.
    bool data(const QString& versionId, QByteArray* data);

    // The next version of this document, numbered one past the highest there
    // is. Never a count of the rows, which would reuse a number if one were
    // ever removed.
    //
    // The 25 MB limit is **not** checked here: it is checked before the file
    // is read, by the service, so that nothing is ever half-stored
    // (DocumentAttachmentLimits::refusalFor, shared with attachments).
    bool insertNext(const QString& spaceId, const QString& fileName, const QByteArray& data,
                    const QString& mimeType, const QString& label, const QString& note,
                    QString* newId = nullptr);

    QString errorString() const;

private:
    QSqlDatabase& m_database;
    QString       m_nodeId;
    QString       m_errorString;
};
