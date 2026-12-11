#pragma once

#include "modules/documents/ui/DocumentLibraryContents.h"

#include <QString>

class DocumentFolderRepository;
class DocumentPageRepository;
class DocumentSpaceRepository;
class QWidget;

// **Reading one library out of the repositories**, and saying so on screen
// when part of it cannot be read (document-library-spec.md §5).
//
// Split out of DocumentLibraryTree, which had reached 370 lines
// (documents-editor-fixes-spec.md §4; CLAUDE.md §9's ~300). The seam is
// where the two jobs meet: the tree draws rows, keeps a selection and
// reports what the reader clicked, and this is the part that asks three
// repositories three questions and puts a message box up when one of them
// fails. None of it touches a QTreeWidgetItem.
//
// **Each read is reported and none of them stops the others.** A folder
// table that cannot be read says nothing about whether the documents can
// be, and half a library on screen with a message about the other half is
// more use than an empty panel.
class DocumentLibraryReader
{
public:
    DocumentLibraryReader(DocumentFolderRepository& folders,
                          DocumentSpaceRepository&  documents,
                          DocumentPageRepository&   pages, QWidget* dialogParent);

    // The folders and documents of `vesselId` — empty for the Company
    // library — and the pages of `documentId`, which is the one document
    // whose pages are loaded (loading every document's would be two queries
    // per document on every edit).
    DocumentLibraryContents read(const QString& vesselId, const QString& documentId,
                                 bool showArchived);

    // Whether this installation may change this library (§4). Asked of the
    // repository rather than of the installation, so there is one answer to
    // it; a failure is reported and read as "no".
    bool mayEdit(const QString& vesselId);

    // Whether this is the office at all, which is the same question asked of
    // the Company library — only the office may change that one.
    bool isOffice();

private:
    DocumentFolderRepository& m_folders;
    DocumentSpaceRepository&  m_documents;
    DocumentPageRepository&   m_pages;
    QWidget*                  m_parent = nullptr;
};
