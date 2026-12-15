#pragma once

#include "modules/documents/domain/DocumentFolder.h"
#include "modules/documents/domain/DocumentSpace.h"
#include "modules/documents/ui/DocumentLibraryNode.h"

#include <QList>
#include <QString>

class DocumentFolderMoves;
class DocumentFolderRemovals;
class DocumentFolderRepository;
class DocumentCreation;
class DocumentPageRemovals;
class DocumentPageRepository;
class DocumentSpaceRepository;
class DocumentSpaceWrites;
class DocumentStandardFolderApplier;
class DocumentStandardFolders;
class QWidget;

// What each item of the library tree's right-click menu **asks the user**,
// and what it does when they answer (document-library-spec.md §5).
//
// Split from the tree for the reason DocumentTreeActions was split from
// DocumentTreePanel: the tree knows what is selected and how to draw it, and
// this knows which question to ask before writing. Each function returns true
// when something changed, so the tree reloads in one place rather than in
// nine.
//
// It asks and reports; it decides nothing. Every rule — may this library be
// changed, is this folder empty, can a folder move there — is the
// repository's, and a refusal is shown in the repository's own words.
class DocumentLibraryActions
{
public:
    DocumentLibraryActions(DocumentFolderRepository& folders, DocumentFolderMoves& folderMoves,
                           DocumentFolderRemovals&        folderRemovals,
                           DocumentSpaceRepository&       documents,
                           DocumentSpaceWrites&           documentWrites,
                           DocumentPageRepository&        pages,
                           DocumentPageRemovals&          pageRemovals,
                           DocumentStandardFolderApplier& standardFolders,
                           DocumentStandardFolders& standardStructure,
                           DocumentCreation& creation, QWidget* parent);

    // New folder… inside the selected folder, or at the top level of the
    // library when nothing is selected.
    bool createFolder(const QString& vesselId, const QString& parentFolderId);

    // New document… of one of the three kinds (§2), in the same place.
    //
    // step4-followups-spec.md §5: a Manual arrives with its first section and
    // a Collection with its first page, so the two ids come back — the
    // caller selects that section and opens it for editing. `newPageId` is
    // empty for a File document, which has no children.
    // §4 of documents-polish-before-import-spec.md: `kind` is now the kind
    // the caller's menu item *preselects*, not the kind that gets made —
    // one dialog explains the three and the reader chooses in it.
    // SpaceKind::Unset is New document… itself, which preselects nothing.
    //
    // `where` is the folder's name, for the dialog's heading.
    bool createDocument(const QString& vesselId, const QString& folderId,
                        SpaceKind preselected, QString* newDocumentId = nullptr,
                        QString* newPageId = nullptr, const QString& where = QString());

    // Rename…, on whichever of the two the node is.
    bool rename(const DocumentLibraryNode& node, const QString& currentName);

    // Move to… / Move to folder… — a list of the folders of this library,
    // plus its top level. A folder cannot be offered itself or its own
    // descendants; the repository refuses it as well, which is what makes
    // that a presentation choice rather than the rule.
    bool moveTo(const DocumentLibraryNode& node, const QList<DocumentFolder>& folders);

    // Delete… — a folder only when it is empty, and §5 says to say why
    // otherwise. A document takes its pages with it, which is asked about
    // plainly because it cannot be undone from the screen.
    bool remove(const DocumentLibraryNode& node, const QString& name);

    // Apply standard folders, on a vessel library (§2). Says how many were
    // added, including "none", because a button that looks as though it did
    // nothing is a button people press again.
    bool applyStandardFolders(const QString& vesselId);

    // Standard vessel folders… — the office editing the structure itself
    // (§5). Returns true when it was changed, because a library on screen
    // may be showing folders that came from it.
    bool editStandardStructure();

private:
    DocumentFolderRepository&      m_folders;
    DocumentFolderMoves&           m_folderMoves;
    DocumentFolderRemovals&        m_folderRemovals;
    DocumentSpaceRepository&       m_documents;
    DocumentSpaceWrites&           m_documentWrites;
    DocumentPageRepository&        m_pages;
    DocumentPageRemovals&          m_pageRemovals;
    DocumentStandardFolderApplier& m_standardFolders;
    DocumentStandardFolders&       m_standardStructure;

    // §5: creating a document and its first section in one transaction. The
    // rule lives in the service layer; this asks it.
    DocumentCreation&              m_creation;
    QWidget*                       m_parent = nullptr;
};
