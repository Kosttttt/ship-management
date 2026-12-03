#pragma once

#include <QString>
#include <QStringList>

class DocumentFolderRepository;
class QSqlDatabase;

// Where a folder sits in its library: Move to…, and the breadcrumb that reads
// the same parentage back out (document-library-spec.md §5).
//
// Split out of DocumentFolderRepository, which was over CLAUDE.md §9's ~300
// lines with all of it in one file. The same seam the pages side already has
// in DocumentPageMoves, and a real one: everything here is about parentage,
// and nothing here touches a folder's name or what is inside it.
//
// It holds SQL for `document_folder` and is used only by its own repository's
// callers, which is what §9 allows for a helper in the repository layer.
//
// **Permission is asked, not re-decided**: every write goes through
// DocumentFolderRepository::findEditable() first, so §4 has one
// implementation and not three.
class DocumentFolderMoves
{
public:
    DocumentFolderMoves(QSqlDatabase& database, DocumentFolderRepository& folders);

    // Re-parents the folder. An empty `newParentId` moves it to the top level
    // of its library, and it lands last among its new siblings.
    //
    // **Refused when the new parent is the folder itself or one of its own
    // descendants**, and when it is in another library. Either would cut the
    // branch off the tree: the folder would be its own ancestor, invisible
    // from the top of any library and impossible to reach again without
    // editing the database by hand.
    bool moveTo(const QString& folderId, const QString& newParentId);

    // The folder names from the top of the library down to this one, for the
    // breadcrumb above the middle column (§5). Reads only, so it needs no
    // permission check beyond the one findById() already applies.
    bool trailFor(const QString& folderId, QStringList* names);

    QString errorString() const;

private:
    // Whether `candidateParentId` is `folderId` itself or sits beneath it.
    bool isOwnDescendant(const QString& folderId, const QString& candidateParentId,
                         bool* isDescendant);

    QSqlDatabase&             m_database;
    DocumentFolderRepository& m_folders;
    QString                   m_errorString;
};
