#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QString>

class DocumentSpaceRepository;
class QSqlDatabase;

// Creating, renaming, moving and deleting a document — the four things the
// right-click menu on a document offers (document-library-spec.md §5).
//
// Split from DocumentSpaceRepository, which was over CLAUDE.md §9's ~300
// lines with both halves in it, along the seam the module already uses on the
// pages side: the repository answers "which documents are there and who may
// touch them", which every screen and every other repository needs, and this
// class holds the four writes.
//
// It holds SQL for `document_space` and nothing else does, which is what §9
// allows for a helper in the repository layer (CLAUDE.md §4 rule 2).
//
// **Permission is asked, not re-decided**: every write here goes through
// DocumentSpaceRepository::findEditable() or its library rule, so §4 has one
// implementation.
class DocumentSpaceWrites
{
public:
    DocumentSpaceWrites(QSqlDatabase& database, DocumentSpaceRepository& documents);

    // A new document in a library, in a folder or at its top level
    // (`folderId` empty). Any of the three kinds (§2).
    //
    // Replaces DocumentSpaceRepository::createCompanySpace(), which could
    // only make a company space of two kinds — a vessel's one space was
    // created for it by DocumentVesselSpaces, which §3.2 retires.
    // `documentNumber` is §4 of documents-polish-before-import-spec.md: the
    // New document dialog asks for it, optionally, and it is written with
    // the rest of the row. Free text, no format enforced — the register's
    // §2 settled that, because the company scheme is inconsistent.
    bool create(const QString& vesselId, const QString& folderId, const QString& name,
                SpaceKind kind, const QString& description, QString* newId = nullptr,
                const QString& documentNumber = QString());

    bool rename(const QString& documentId, const QString& name);

    // Move to folder… (§5). An empty `folderId` moves it to the top level of
    // its own library. **A document never changes library**: the libraries
    // are the office's and the ships', and moving a manual from one to the
    // other is not a move but a copy, which step 6's packages are for.
    bool moveToFolder(const QString& documentId, const QString& folderId);

    // Soft delete (CLAUDE.md §6.4). The caller is responsible for the pages:
    // DocumentPageRepository::softDeleteSpacePages() takes them, and the
    // screen asks first (§5).
    bool softDelete(const QString& documentId);

    QString errorString() const;

private:
    QSqlDatabase&            m_database;
    DocumentSpaceRepository& m_documents;
    QString                  m_errorString;
};
