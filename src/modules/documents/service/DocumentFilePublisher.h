#pragma once

#include "modules/documents/domain/DocumentControl.h"

#include "modules/documents/domain/DocumentFileVersion.h"

#include <QByteArray>
#include <QList>
#include <QString>

class DocumentFileVersions;
class DocumentRevisionStore;
class DocumentSpaceRepository;
class QSqlDatabase;

// What a **File document** does: a new version is uploaded, then published
// with a note and an optional revision label; every version is kept, and only
// the published one is current (document-library-spec.md §2).
//
// The same two-step shape as a page's draft → publish, and deliberately so:
// an approved plan that changed on screen the moment somebody dropped a file
// on it would be a controlled document that nobody controls.
//
// In the service layer because it is a workflow across two tables —
// `document_file_version` and `document_space_revision` — and because the
// rule "what is current is what the latest revision names" is a business
// rule, not a query (CLAUDE.md §4).
class DocumentFilePublisher
{
public:
    DocumentFilePublisher(QSqlDatabase& database, DocumentSpaceRepository& documents,
                          DocumentFileVersions& versions, DocumentRevisionStore& revisions);

    // The document as it stands: the version in force, and anything uploaded
    // since. Worked out from the rows every time it is asked for, never
    // stored (CLAUDE.md §6.7).
    bool stateOf(const QString& documentId, DocumentFileState* state);

    // Every version, newest first, for History (§5).
    bool versionsOf(const QString& documentId, QList<DocumentFileVersion>* versions);

    // Upload new version… The bytes are read by the screen, as they are for
    // an attachment, and the **25 MB limit is checked before anything is
    // written** (§2, shared with attachments through
    // DocumentAttachmentLimits).
    //
    // The document then has unpublished changes until it is published.
    bool upload(const QString& documentId, const QString& fileName, const QByteArray& data,
                const QString& mimeType, const QString& label, const QString& note,
                QString* newVersionId = nullptr);

    // Publish… — gives the newest uploaded version a revision number of the
    // document's own, with the note. Refused when there is nothing pending:
    // a revision that changed nothing is a line in the Record of Revisions
    // that means nothing.
    //
    // `publishedNumber` gets the Rev N it was given, for the message
    // afterwards.
    // `control` is §3.2's revision line, required of every new revision and
    // refused here rather than only in the dialog (§8).
    bool publish(const QString& documentId, const QString& note,
                 const DocumentRevisionControl& control, int* publishedNumber = nullptr);

    // Whether the document has a version nobody has published yet — the
    // tree's marker, and the same question DocumentPageStatus answers for a
    // page (documents-layout-spec.md §1).
    bool hasUnpublishedChanges(const QString& documentId, bool* changed);

    QString errorString() const;

private:
    // Finds the document, checks it really is a File document, and checks
    // this installation may change its library (§4). The three lines that
    // start upload() and publish() alike.
    bool findEditableFile(const QString& documentId);

    QSqlDatabase&            m_database;
    DocumentSpaceRepository& m_documents;
    DocumentFileVersions&    m_versions;
    DocumentRevisionStore&   m_revisions;
    QString                  m_errorString;
};
