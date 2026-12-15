#pragma once

#include <QString>

// What is selected in the library tree (document-library-spec.md §5).
//
// The tree holds three kinds of thing — folders, documents, and the pages of
// a document — and nearly everything the screen does depends on which kind is
// under the pointer: what the middle column shows, which right-click menu
// items apply, whether the attachments panel belongs on screen at all.
//
// One small type rather than three ids and a pair of booleans, because the
// three are mutually exclusive and "a page id and a folder id both set" is a
// state no code should have to consider.
struct DocumentLibraryNode {
    enum class Kind {
        None, // nothing selected, or an empty library
        Folder,
        Document,
        Page
    };

    Kind    kind = Kind::None;
    QString id;

    // The document a page belongs to, so the screen does not have to walk up
    // the tree to find out which manual it is reading. Empty for a folder.
    QString documentId;

    // **Which document this row belongs to**: a page's own document, a
    // document itself, nothing for a folder. Empty means "no document".
    //
    // A property of the row, so it is answered here and in no other place.
    // It was written out by hand in three (documents-polish-before-import-
    // spec.md §5), and the three had to agree: the screen asks it when a
    // row is clicked, and again when a rebuilt tree restores a selection
    // with its signals blocked, so currentItemChanged never fires. When
    // they disagreed the screen showed a manual while no document was
    // open — "This document has no pages yet" on a manual that had pages.
    QString owningDocumentId() const
    {
        if (isPage()) {
            return documentId;
        }
        if (isDocument()) {
            return id;
        }
        return QString();
    }

    bool isNone() const { return kind == Kind::None; }
    bool isFolder() const { return kind == Kind::Folder; }
    bool isDocument() const { return kind == Kind::Document; }
    bool isPage() const { return kind == Kind::Page; }
};
