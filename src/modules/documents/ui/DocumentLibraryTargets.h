#pragma once

#include "modules/documents/ui/DocumentLibraryTreeBuilder.h"

#include <QHash>
#include <QString>

// **Where each New item will create, worked out from the selection**
// (documents-discoverability-spec.md §3).
//
// §3's rule is that every item of the New ▾ menu *says where it will go*:
// "New folder in 'Office'", "New section in 'Deck Manual'". §1 is what
// happens without that — the developer created three folders as pages of a
// manual, because the menu he was given offered pages and did not say so.
//
// The target rules, verbatim from §3: a folder selected → inside it; a
// document or section selected → the folder that holds the document (and,
// for sections, that document); nothing selected → top of the library.
//
// A plain struct and one function over the lists the tree has already
// loaded, like DocumentLibraryTrail beside it: no widgets, so §8's test can
// ask "what would each item say, and where would it create" for every kind
// of selection without building a screen.
struct DocumentLibraryTargets {
    // The folder a new folder or document goes into. Empty = the top level
    // of the library, which is a real answer rather than "none".
    QString folderId;

    // What to call that place in the menu. Empty when it is the top level,
    // and `folderLabel()` is what the menu actually shows.
    QString folderName;

    // The document a new section or page goes into — the selected document,
    // or the one the selected section belongs to. Empty when neither is
    // selected, and then no section item is offered at all.
    QString   documentId;
    QString   documentName;
    SpaceKind documentKind = SpaceKind::Unset;

    // The section a new subsection goes under. Set only when a section (a
    // page) is what is selected, because "under" needs something to be
    // under.
    QString sectionId;
    QString sectionName;

    // Whether that document can hold children at all: a File document is the
    // file itself, so no section or page item is offered for one.
    bool documentHoldsChildren() const
    {
        return !documentId.isEmpty()
               && (documentKind == SpaceKind::Manual || documentKind == SpaceKind::Collection);
    }

    bool hasSection() const { return !sectionId.isEmpty(); }

    // Whether that document has been withdrawn from use
    // (document-control-register-spec.md §3.5), which decides whether the ⋯
    // menu offers Archive or Unarchive. Carried here beside the document it
    // is about rather than asked for separately, so the menu cannot offer
    // both or neither.
    bool documentIsArchived = false;

    // "Office", or "the top of the library" — the words the menu item ends
    // with, so a reader knows where the thing will appear before pressing.
    QString folderLabel() const;

    static DocumentLibraryTargets
    forSelection(const DocumentLibraryNode&                  node,
                 const DocumentLibraryTreeBuilder::Contents& contents,
                 const QHash<QString, QString>&              pageTitles);
};
