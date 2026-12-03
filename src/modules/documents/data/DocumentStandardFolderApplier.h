#pragma once

#include <QString>

class DocumentFolderRepository;
class DocumentLibraryScope;
class DocumentStandardFolders;
class QSqlDatabase;
class VesselRepository;

// **Apply standard folders** (document-library-spec.md §2, §5): puts the
// office's standard structure into a vessel's library, adding the folders
// that are missing and nothing else.
//
// Split from DocumentStandardFolders, which owns the structure itself, along
// the division the screen already makes: one menu item edits the template,
// the other uses it. Both are in the repository layer (CLAUDE.md §4 rule 2);
// this one writes `document_folder` through
// DocumentFolderRepository::insert() rather than with an INSERT of its own,
// so the SQL that creates a folder exists in exactly one place.
//
// Together they replace DocumentVesselSpaces, which used to give every vessel
// one automatic space. §3.2 retires that: the standard folders take its
// place, and the space each vessel already had became a Collection document
// at the top of its library.
class DocumentStandardFolderApplier
{
public:
    DocumentStandardFolderApplier(QSqlDatabase& database, DocumentLibraryScope& scope,
                                  DocumentFolderRepository& folders,
                                  VesselRepository&         vessels);

    // Adds the missing folders of the structure to one vessel's library.
    //
    // **Idempotent.** A second run adds nothing, because a folder created
    // from a standard row carries that row's id
    // (DocumentFolder::standardFolderId) and is found by it rather than by a
    // name somebody may since have changed.
    //
    // **Never moves, renames or deletes.** A folder the ship renamed keeps
    // its name. A folder the ship moved stays where the ship put it, and the
    // standard folders beneath it follow it there rather than being made
    // again at the top. A folder the ship deleted is **not** put back: the
    // row is still there with is_deleted set, so it is found and left alone,
    // which is what "adds missing folders only" has to mean where deletion is
    // soft (CLAUDE.md §6.4).
    bool applyTo(const QString& vesselId, int* addedCount = nullptr);

    // Every vessel library this installation may change, for the case §2
    // calls "new vessels automatically": a vessel just added to the fleet
    // gets the structure without anybody pressing anything.
    bool applyToAllVessels(int* addedCount = nullptr);

    QString errorString() const;

private:
    // The folder in that library created from that standard row, if any —
    // **deleted ones included**, which is what makes "never put it back"
    // work.
    bool existingFor(const QString& vesselId, const QString& standardFolderId,
                     QString* folderId);

    // Depth-first, parents before children, so a child's parent always
    // exists by the time the child is created.
    bool applyBranch(const QString& vesselId, const QString& standardParentId,
                     const QString& libraryParentId, int* addedCount);

    QSqlDatabase&             m_database;
    DocumentLibraryScope&     m_scope;
    DocumentFolderRepository& m_folders;
    VesselRepository&         m_vessels;
    QString                   m_errorString;
};
