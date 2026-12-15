#pragma once

#include "modules/documents/domain/DocumentFolder.h"
#include "modules/documents/domain/DocumentPage.h"
#include "modules/documents/domain/DocumentSpace.h"
#include "modules/documents/ui/DocumentLibraryNode.h"

#include <QHash>
#include <QList>
#include <QString>

// **What one library holds**, read from the repositories and handed to
// DocumentLibraryTreeBuilder to draw (document-library-spec.md §5).
//
// Split out of that class, which had reached 336 lines
// (documents-editor-fixes-spec.md §4; CLAUDE.md §9's ~300). It is the right
// seam rather than merely a convenient one: this is the data, it knows
// nothing about QTreeWidget, and its two questions — what a node is called
// and which document it is in — are answered by looking through these three
// lists and nowhere else. The builder keeps `Contents` as an alias for it,
// so every caller reads as it did.
struct DocumentLibraryContents {
    QList<DocumentFolder> folders;
    QList<DocumentSpace>  documents;

    // Of `currentDocumentId` only. Loading every page of every document
    // would be a revision query and an attachment query for each of them on
    // every reload, and a reload happens after every edit.
    QList<DocumentPage> pages;
    QString             currentDocumentId;

    // What a node is called, for a Rename box and a delete confirmation.
    // Here rather than in the panel because this struct is what knows the
    // three lists.
    QString nameOf(const DocumentLibraryNode&     node,
                   const QHash<QString, QString>& pageTitles) const;

    // The document a node is in: the document itself, or the one a page
    // belongs to. An empty document for a folder.
    DocumentSpace documentOf(const DocumentLibraryNode& node) const;

    // The same by id, for the screen's "which document is open", which
    // holds an id rather than a row.
    DocumentSpace documentById(const QString& id) const;
};
