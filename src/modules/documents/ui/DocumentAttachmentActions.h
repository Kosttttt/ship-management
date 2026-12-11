#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QString>

class DocumentAttachmentFiles;
class DocumentAttachmentRemovals;
class DocumentAttachmentRepository;
class DocumentAttachmentVersions;
class QWidget;

// What each button of the Attachments list asks before it acts
// (document-attachments-search-spec.md §1.1, §1.3, §1.4).
//
// The same split as DocumentTreeActions beside DocumentTreePanel: the panel
// draws the list and knows what is selected, and this knows what each button
// asks and what it then calls. Neither decides a rule — the size limit is the
// domain's, the write rule is the repository's, and where a temporary copy
// may be written is the file service's (CLAUDE.md §4 rule 3).
//
// Every function **returns true when something changed**, so the panel and
// the page above it reload in one place rather than each action remembering.
class DocumentAttachmentActions
{
public:
    DocumentAttachmentActions(DocumentAttachmentRepository& attachments,
                              DocumentAttachmentVersions&   versions,
                              DocumentAttachmentRemovals&   removals,
                              DocumentAttachmentFiles& files, QWidget* dialogParent);

    // Add file… — chooses a file, asks for a description, and attaches it as
    // v1. The size rule refuses before anything is read into the database
    // (§1.3).
    bool add(const QString& pageId);

    // Upload new version… — another version of a file already there.
    bool uploadVersion(const QString& attachmentId);

    // Open — a copy in the program's own folder, and the notice that says so
    // (§1.4).
    void open(const QString& attachmentId);

    // Save as… — wherever the user picks.
    void saveAs(const QString& attachmentId);

    // Remove, or Undo remove. A published file is marked and leaves with the
    // page's next revision; one that was never published goes now, and the
    // confirmation says which is about to happen (§1.2).
    bool removeOrUndo(const QString& attachmentId);

    // Versions… — every version, each openable and saveable (§1.1).
    void showVersions(const QString& attachmentId);

    // **The word for this document's children**
    // (documents-editor-fixes-spec.md §3.2): "section" in a Manual, "page"
    // in a Collection. Set by DocumentsWidget whenever the selected document
    // changes, which is the one place that knows.
    void setDocumentKind(SpaceKind kind) { m_kind = kind; }

    // Opens or saves one named version, which Versions… also offers.
    void openVersion(const QString& versionId);
    void saveVersionAs(const QString& versionId);

private:
    // Reads a file from disk, refusing one that cannot be read. The size rule
    // is asked by the repository, which is where a refusal must happen even
    // if a screen forgets to ask.
    bool readFile(const QString& path, QByteArray* data);

    DocumentAttachmentRepository& m_attachments;
    DocumentAttachmentVersions&   m_versions;
    DocumentAttachmentRemovals&   m_removals;
    DocumentAttachmentFiles&      m_files;
    QWidget*                      m_parent = nullptr;
    SpaceKind                     m_kind   = SpaceKind::Collection;
};
