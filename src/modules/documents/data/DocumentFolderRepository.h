#pragma once

#include "modules/documents/domain/DocumentFolder.h"

#include <QList>
#include <QString>

#include <optional>

class DocumentLibraryScope;
class QSqlDatabase;

// Reads and writes `document_folder`. The only file holding SQL for it
// (CLAUDE.md §4 rule 2), together with its two helpers below.
//
// Who may change what is enforced here, through DocumentLibraryScope
// (document-library-spec.md §4) — not by the screen, which only greys its
// menu items so that nobody is told off after typing.
//
// Moving folders about is DocumentFolderMoves and taking one away is
// DocumentFolderRemovals, beside this class: the same three-way split the
// pages side already has, and for the same reason (CLAUDE.md §9).
class DocumentFolderRepository
{
public:
    DocumentFolderRepository(QSqlDatabase& database, DocumentLibraryScope& scope,
                             const QString& nodeId);

    // Every folder of one library, by parent and then position and name. The
    // screen builds the tree from parentId; one query is cheaper and simpler
    // than one per level, and a library has tens of folders, not thousands.
    //
    // A library this installation may not see comes back empty rather than as
    // an error: "there is nothing here for you" is the honest answer, and the
    // same one an empty library gives.
    bool list(const QString& vesselId, QList<DocumentFolder>* folders);

    bool findById(const QString& id, std::optional<DocumentFolder>* folder);

    // A new folder at the end of its parent's children. An empty `parentId`
    // puts it at the top level of the library.
    bool create(const QString& vesselId, const QString& parentId, const QString& name,
                QString* newId = nullptr);

    bool rename(const QString& folderId, const QString& name);

    // --- Shared with the two helpers, so §4 has one implementation.

    // Finds the folder and checks this installation may change its library.
    // The three lines that start rename, move and delete alike; a helper
    // asks this rather than deciding permission a second time.
    bool findEditable(const QString& folderId, DocumentFolder* folder);

    // One past the last child of that parent in that library, so a folder
    // lands at the end of its siblings rather than wherever a default puts it.
    int nextPosition(const QString& vesselId, const QString& parentId);

    // §4's write rule for a whole library, for the screen to grey its menu
    // items with. The repository refuses regardless.
    bool mayEdit(const QString& vesselId, bool* editable);

    // Writes one folder row as given, position, standard folder and all.
    //
    // Public because DocumentStandardFolders builds the folder a standard row
    // corresponds to and asks this class to write it, which keeps the INSERT
    // for `document_folder` in exactly one place (CLAUDE.md §4 rule 2). It
    // checks permission like everything else here.
    bool insert(const DocumentFolder& folder, QString* newId = nullptr);

    QString errorString() const;

private:
    // Fails with §4's sentence when this installation may not change that
    // library.
    bool checkMayEdit(const QString& vesselId);

    QSqlDatabase&         m_database;
    DocumentLibraryScope& m_scope;
    QString               m_nodeId;
    QString               m_errorString;
};
