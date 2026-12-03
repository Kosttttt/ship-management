#pragma once

#include <QString>

class DocumentFolderRepository;
class QSqlDatabase;

// Taking a folder out of a library — and the rule that stops it
// (document-library-spec.md §5: "Delete (empty folders only; say why
// otherwise)").
//
// Split out of DocumentFolderRepository by CLAUDE.md §9, along the same seam
// as DocumentPageRemovals on the pages side. The two belong together: "is
// this folder empty" exists only so that Delete can answer it, and the
// screen asks it before it offers the menu item at all.
//
// **Permission is asked, not re-decided**: through
// DocumentFolderRepository::findEditable(), so §4 has one implementation.
class DocumentFolderRemovals
{
public:
    DocumentFolderRemovals(QSqlDatabase& database, DocumentFolderRepository& folders);

    // Whether the folder holds no sub-folder and no document. `whyNot` gets a
    // sentence naming what is in the way, because "cannot delete" with no
    // reason makes a person try again rather than look inside.
    bool isEmpty(const QString& folderId, bool* empty, QString* whyNot = nullptr);

    // Soft delete (CLAUDE.md §6.4), and only an empty folder. Deleting one
    // with documents in it would hide them with no way back: they would be in
    // no library's tree and still in the table.
    bool softDelete(const QString& folderId);

    QString errorString() const;

private:
    QSqlDatabase&             m_database;
    DocumentFolderRepository& m_folders;
    QString                   m_errorString;
};
