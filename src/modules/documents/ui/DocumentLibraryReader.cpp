#include "modules/documents/ui/DocumentLibraryReader.h"

#include "modules/documents/data/DocumentFolderRepository.h"
#include "modules/documents/data/DocumentPageRepository.h"
#include "modules/documents/data/DocumentSpaceRepository.h"
#include "modules/documents/domain/DocumentWords.h"

#include <QMessageBox>

DocumentLibraryReader::DocumentLibraryReader(DocumentFolderRepository& folders,
                                             DocumentSpaceRepository&  documents,
                                             DocumentPageRepository&   pages,
                                             QWidget*                  dialogParent)
    : m_folders(folders)
    , m_documents(documents)
    , m_pages(pages)
    , m_parent(dialogParent)
{
}

DocumentLibraryContents DocumentLibraryReader::read(const QString& vesselId,
                                                    const QString& documentId,
                                                    bool           showArchived)
{
    DocumentLibraryContents contents;
    contents.currentDocumentId = documentId;

    if (!m_folders.list(vesselId, &contents.folders)) {
        QMessageBox::warning(m_parent, QObject::tr("Could not read the folders"),
                             m_folders.errorString());
    }
    if (!m_documents.listIn(vesselId, &contents.documents, showArchived)) {
        QMessageBox::warning(m_parent, QObject::tr("Could not read the documents"),
                             m_documents.errorString());
    }
    if (documentId.isEmpty()) {
        return contents;
    }

    if (!m_pages.listTree(documentId, &contents.pages)) {
        // §3.2's word for this document's children: "Could not read the
        // sections" of a manual. The document is already in `contents`, so
        // its kind is known without another query.
        DocumentLibraryNode open;
        open.kind = DocumentLibraryNode::Kind::Document;
        open.id   = documentId;
        QMessageBox::warning(m_parent,
                             QObject::tr("Could not read the %1")
                                 .arg(DocumentWords::childPlural(
                                     contents.documentOf(open).kind)),
                             m_pages.errorString());
    }
    return contents;
}

bool DocumentLibraryReader::mayEdit(const QString& vesselId)
{
    bool editable = false;
    if (!m_documents.mayEditLibrary(vesselId, &editable)) {
        QMessageBox::warning(m_parent, QObject::tr("Could not read the library"),
                             m_documents.errorString());
        return false;
    }
    return editable;
}

bool DocumentLibraryReader::isOffice()
{
    // Only the office may change the Company library (§4), so being allowed
    // to is the same question as being the office. A failure here is not
    // reported: mayEdit() has already said so for the library on screen, and
    // two message boxes for one unreadable table is noise.
    bool editable = false;
    return m_documents.mayEditLibrary(QString(), &editable) && editable;
}
