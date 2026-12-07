#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QString>

class DocumentPageRepository;
class DocumentSpaceWrites;
class QSqlDatabase;

// **Creating a document that is ready to be written in**
// (step4-followups-spec.md §5).
//
// What the developer saw: New Manual, then New section, then Edit — three
// steps before typing a word. A new Manual now arrives with its first
// section, "1 General"; a new Collection with its first page, "New page".
// Both are ordinary draft sections: renamed by editing the title, deleted
// like any other. A File document is unchanged, because it is the file
// itself and has no children.
//
// **In the service layer** because it is a workflow across two tables, and
// because "a manual starts with one section" is a rule rather than a
// presentation choice (CLAUDE.md §4 rule 3). The right-click menu, §3's
// New ▾ button and the middle column's "New document here" all reach it, and
// a rule that lived in one of them would not hold in the other two.
//
// The document and its first section land **together or not at all**: a
// manual whose section was written and whose own row was not is not a thing
// anybody could find or fix from the screen.
class DocumentCreation
{
public:
    DocumentCreation(QSqlDatabase& database, DocumentSpaceWrites& documents,
                     DocumentPageRepository& pages);

    // `newPageId` is set only for a Manual or a Collection, and left empty
    // for a File document — which is how the caller knows whether there is
    // anything to open for editing.
    bool create(const QString& vesselId, const QString& folderId, const QString& name,
                SpaceKind kind, const QString& description, QString* newDocumentId,
                QString* newPageId);

    QString errorString() const;

private:
    QSqlDatabase&           m_database;
    DocumentSpaceWrites&    m_documents;
    DocumentPageRepository& m_pages;
    QString                 m_errorString;
};
