#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QList>
#include <QString>

#include <optional>

class DocumentLibraryScope;
class QSqlDatabase;

// Reads and writes `document_space`. The only file holding SQL for it
// (CLAUDE.md §4 rule 2).
//
// **The table now holds documents** — Manual, Collection or File — rather
// than spaces (document-library-spec.md §2, §3; CLAUDE.md §5). The class
// keeps its name because the table does, and for the same reason: renaming
// both would mean rewriting every query and every test in the module for no
// change in behaviour.
//
// Who sees and may change what is enforced here, through
// DocumentLibraryScope (§4) — one implementation shared with the folder
// repository, because CLAUDE.md §3 is explicit that the vessel filter belongs
// in the Repository layer and in one place: "A screen that forgets would leak
// another vessel's data to a crew member."
class DocumentSpaceRepository
{
public:
    DocumentSpaceRepository(QSqlDatabase& database, DocumentLibraryScope& scope,
                            const QString& nodeId);

    // Every document this installation may see, Company library first, each
    // library by position and then name. What search needs, which looks
    // across both libraries (§5).
    //
    // `includeArchived` false — the default — leaves out the documents §3.5
    // withdrew from use. The tree, search and every drop-down want that;
    // the register and the archive itself ask for true.
    bool list(QList<DocumentSpace>* documents, bool includeArchived = false);

    // The documents of one library. What the tree needs, which shows one
    // library at a time. A library this installation may not see comes back
    // empty rather than as an error.
    bool listIn(const QString& vesselId, QList<DocumentSpace>* documents,
                bool includeArchived = false);

    bool findById(const QString& id, std::optional<DocumentSpace>* document);

    // Creating, renaming, moving and deleting a document are
    // DocumentSpaceWrites, beside this class (CLAUDE.md §9): this one answers
    // "which documents are there and who may touch them", which is what
    // every screen and every other repository needs, and the writes are what
    // four menu items need.

    // §4's write rule for one document, for the screen to grey its menu items
    // with. The repository refuses regardless; this is so a person is not
    // told off after typing.
    // False for an archived document as well as for a library this
    // installation may not change (§3.5): a withdrawn document is read-only,
    // and the screens read this to decide whether to offer editing.
    bool mayEdit(const DocumentSpace& document);

    // The same question about a whole library, for the menu items that are
    // about the library rather than about one document — New folder, New
    // document, Apply standard folders.
    bool mayEditLibrary(const QString& vesselId, bool* editable);

    QString errorString() const;

    // Finds the document and checks this installation may change it. The
    // three lines that start rename, move and delete alike — public so
    // DocumentSpaceWrites asks §4's rule rather than deciding it a second
    // time.
    // It also refuses an **archived** document, which §3.5 makes read-only:
    // one place for that rule too, so no write in the module has to remember
    // it and no screen can get round it by not greying a button.
    bool findEditable(const QString& documentId, DocumentSpace* document);

    // The same permission question **without** the archived refusal, for
    // Archive and Unarchive themselves (§3.5) — findEditable() would refuse
    // the one write that has to work on an archived document.
    bool findArchivable(const QString& documentId, DocumentSpace* document);

    // One past the last document of that folder in that library, so a new or
    // moved document lands at the end of its neighbours.
    int nextPosition(const QString& vesselId, const QString& folderId);

    // The library scope these two classes share, for DocumentSpaceWrites to
    // ask the same questions of.
    DocumentLibraryScope& scope() { return m_scope; }

    QString nodeId() const { return m_nodeId; }

private:

    QSqlDatabase&         m_database;
    DocumentLibraryScope& m_scope;
    QString               m_nodeId;
    QString               m_errorString;
};
