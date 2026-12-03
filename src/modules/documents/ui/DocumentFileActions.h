#pragma once

#include <QByteArray>
#include <QString>

class DocumentAttachmentFiles;
class DocumentFilePublisher;
class DocumentFileVersions;
class QWidget;

// What each button of the File document view asks before it acts
// (document-library-spec.md §5: Open, Save as…, Upload new version…,
// Publish…, History).
//
// The same split as DocumentAttachmentActions beside the Attachments list:
// the view draws what is there, and this knows what each button asks and
// what it then calls. Neither decides a rule — the 25 MB limit and "what is
// current is what the latest revision names" are the service's, and where a
// temporary copy may be written is the file service's (CLAUDE.md §4 rule 3).
//
// **The file service is shared with attachments, not copied.** §3 of the spec
// asks for the attachment file storage to be reused, and Open writing a copy
// into the program's own folder — and saying so — is written once here too.
//
// Every function that changes something **returns true when it did**, so the
// view and the tree above it reload in one place.
class DocumentFileActions
{
public:
    DocumentFileActions(DocumentFilePublisher& publisher, DocumentFileVersions& versions,
                        DocumentAttachmentFiles& files, QWidget* dialogParent);

    // Upload new version… — chooses a file, asks for the office's label and
    // a note, and stores it as the next version. The document then has
    // unpublished changes, which the message says, because the view goes on
    // handing out the published version until somebody publishes.
    bool upload(const QString& documentId);

    // Publish… — asks for the revision note, then gives the newest uploaded
    // version the document's next revision number.
    bool publish(const QString& documentId);

    // Open / Save as… the version in force, or the uploaded one when there
    // is one — DocumentFileState::latest() decides, so the person acts on
    // what the screen is showing them.
    void open(const QString& versionId);
    void saveAs(const QString& versionId);

    // History — every version, each openable and saveable.
    void showHistory(const QString& documentId, const QString& documentName);

private:
    bool readFile(const QString& path, QByteArray* data);

    DocumentFilePublisher&   m_publisher;
    DocumentFileVersions&    m_versions;
    DocumentAttachmentFiles& m_files;
    QWidget*                 m_parent = nullptr;
};
